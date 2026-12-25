/*
 * sv_takeover.c - a LAN game outlives its host, the next host's side (docs/architecture/host-migration.md). This machine
 * was a guest and goes on from its copy of the game (sv_handover.c, client/cl_handover.c). The copy's save is loaded as
 * a multiplayer save's lobby loads one, with this machine's player on its own row. The game keeps its id and everyone's
 * slot its token, so the others come in as after a lost connection (sv_lan.c), but nobody is told that they were gone.
 *
 * They do not know where the game is now, so this server calls each of them where the old host knew it, and the old
 * host too when that is still there. The world stands still until all have come or were waited for long enough.
 */
#include "server.h"

#define TAKEOVER_COME_MSEC 30000 // ms a player has to come: the last of a lost host's guests notices it 10 s after the
                                 // first (CL_TIMEOUT_MSEC), and a machine of our tests loaded the game in 1 to 6 s

static struct {
    bool loading;      /* SV_TakeOver runs: the SV_Map in it is this game's, not another one's */
    bool ready;        /* the game stands here: they can come */
    bool goes_on;      /* and goes on with whoever came */
    bool left, failed; /* the old host left on purpose; nobody came who should have */
    uint32_t player, lost;      /* takeOver_t's */
    uint32_t expected, missing; /* bits by player number: who was in the game at the copy; who of them did not come */
    uint32_t since;    /* svs.realtime from which the game went on */
    double called;     /* Com_MonotonicMilliseconds() of the last calls */
    netadr_t host;     /* the old host's server */
    hostCopy_t copy;
} sv_take;

void SV_TakeOverReset(void) { if (!sv_take.loading) memset(&sv_take, 0, sizeof(sv_take)); }

/* The lobby row of a map player, MAX_PLAYERS for one that has none (it came into the running game to watch). */
static uint32_t SV_TakeOverRow(uint32_t player) {
    FOR_LOOP(i, svs.lobby.slot_count) if (svs.lobby.slots[i].map_player == player) return i;
    return MAX_PLAYERS;
}

/* The saved players as a lobby that starts at once: this machine's player on its own row, the others as taken, for a
 * Human row nobody has taken is no player when the map starts. The row of a host that left is open, as that of a saved
 * player nobody took (SV_LobbyLoadGone). */
static bool SV_TakeOverLobby(saveLobby_t const *lobby) {
    SV_StartLobby(lobby->map);
    if (sv.state != ss_lobby) return false;
    svs.lobby.options = lobby->options, svs.lobby.slot_count = lobby->count;
    FOR_LOOP(i, lobby->count) {
        lobbySlot_t *slot = &svs.lobby.slots[i];
        *slot = lobby->slots[i];
        if (sv_take.left && slot->map_player == sv_take.copy.host) slot->type = LOBBY_SLOT_OPEN;
        slot->client = MAX_CLIENTS, slot->occupied = slot->type == LOBBY_SLOT_HUMAN;
    }
    return SV_LobbyAssignClientToSlot(0, SV_TakeOverRow(sv_take.player));
}

/* Every player of the game keeps its claim on its slot. Those who were in it at the copy are on their way here; the old
 * host has left for good, or its slot waits as any player's whose machine crashed. */
static void SV_TakeOverSlots(void) {
    svs.rejoin.game = sv_take.copy.game;
    FOR_LOOP(i, sv_take.copy.count) {
        hostCopyPlayer_t const *row = &sv_take.copy.players[i];
        if (row->player >= MAX_PLAYERS) continue;
        bool const own = row->player == sv_take.player, host = row->player == sv_take.copy.host;
        rejoinSlot_t *slot = &svs.rejoin.players[row->player];
        *slot = (rejoinSlot_t){ .token = row->token, .lobby_slot = SV_TakeOverRow(row->player), .since = svs.realtime,
                                .client = own ? 0 : MAX_CLIENTS, .address = row->address, .delay = row->delay,
                                .away = !own, .moved = row->here && !own && !host };
        strlcpy(slot->name, row->name, sizeof(slot->name));
        if (slot->moved) sv_take.expected |= 1u << row->player;
        if (host && sv_take.left) slot->away = false, slot->gone = true, sv.load_gone |= 1u << row->player;
    }
}

/* Goes on with the game of a copy. False when it cannot: what is left of it here is SV_Shutdown's. */
bool SV_TakeOver(takeOver_t const *over) {
    saveLobby_t lobby;
    char speed[12];
    bool ok;

    Com_ServerWorkerJoin(); /* main-thread callers wait for a running server frame (common/main.c) */
    memset(&sv_take, 0, sizeof(sv_take));
    if (!ge) SV_InitGameProgs();
    if (!ge->GetSaveLobby(over->path, &lobby) || !NET_OpenAnyServerPort()) {
        fprintf(stderr, "SV_TakeOver: the copy has no readable lobby, or no port is free for a server\n");
        return false;
    }
    sv_take.loading = true;
    sv_take.left = over->left, sv_take.player = over->player, sv_take.lost = over->lost;
    sv_take.host = over->host, sv_take.copy = *over->copy;
    snprintf(speed, sizeof(speed), "%u", (unsigned)over->copy->speed);
    Cvar_Set("sv_game_speed", speed); /* a save does not hold the speed, which the map's start reads here */
    ok = SV_TakeOverLobby(&lobby);
    if (ok) {
        over->before_map(lobby.map);
        ok = SV_LoadGameFile(over->path, lobby.map);
    }
    sv_take.loading = false;
    if (!ok) {
        fprintf(stderr, "SV_TakeOver: %s could not be loaded from the copy\n", lobby.map);
        SV_TakeOverReset();
        return false;
    }
    SV_TakeOverSlots();
    sv_take.ready = true, sv_take.called = 0; /* the next call goes out at once */
    fprintf(stderr, "SV_TakeOver: player %u goes on with the game from %u ms\n", (unsigned)over->player,
            (unsigned)over->copy->time);
    return true;
}

/* Where a player of the game can be called. One on the old host's own computer (127.x.x.x) is at that host's address
 * as seen from here. */
static netadr_t SV_TakeOverAddress(netadr_t const *known) {
    netadr_t to = *known;
    if (to.type == NA_IP && to.ip[0] == 127) memcpy(to.ip, sv_take.host.ip, sizeof(to.ip));
    return to;
}

/* Tells everyone still on the way where the game is now, and an old host that left on purpose that the game is in good
 * hands. It begins with the load, so that nobody passes this machine over for the time that takes, and tells the old
 * host a while longer: were every call to it lost, it would go on with the game as well. Each call names the token of
 * the player it is for, which only a copy of the game holds. */
void SV_TakeOverCall(void) {
    double const now = Com_MonotonicMilliseconds();
    if ((!sv_take.loading && !sv_take.ready) || now - sv_take.called < BZ_HOST_CALL_MSEC) return;
    sv_take.called = now;
    FOR_LOOP(i, sv_take.copy.count) {
        hostCopyPlayer_t const *row = &sv_take.copy.players[i];
        bool const host = row->player == sv_take.copy.host;
        if (row->player >= MAX_PLAYERS || row->player == sv_take.player || !row->here || (host && !sv_take.left) ||
            (sv_take.ready && !host && !svs.rejoin.players[row->player].moved)) continue;
        Netchan_OutOfBandPrint(NS_SERVER, host ? sv_take.host : SV_TakeOverAddress(&row->address),
                               BZ_HOST_CALL_TAG " %d %u\n%016llx %d", BZ_PROTOCOL_VERSION, (unsigned)sv_take.player,
                               (unsigned long long)row->token, sv_take.ready);
    }
}

/* The game goes on with whoever came; the slots of the others wait for them as after any lost connection. */
static void SV_TakeOverGo(void) {
    fprintf(stderr, "SV_TakeOver: the game goes on, %u ms of play lost\n", (unsigned)sv_take.lost);
    sv_take.goes_on = true, sv_take.since = svs.realtime;
    FOR_LOOP(p, MAX_PLAYERS) svs.rejoin.players[p].moved = false; /* one still loading comes back to a running game */
    ge->HostTransfer(HOST_TAKEN, sv_take.player, (sv_take.lost + 500) / 1000);
    FOR_LOOP(p, MAX_PLAYERS) if (sv_take.missing & (1u << p)) SV_RejoinMissing(p);
    if (!sv_take.left && sv_take.copy.host < MAX_PLAYERS) SV_RejoinMissing(sv_take.copy.host);
}

/* After each server frame. SV_HoldForLoadingPlayers holds the game while a slot is still `moved`. When some were in the
 * game and none of them comes, they play on elsewhere, and one game must not become two: this machine had lost the
 * network, not the host, or a leaving host gave the game to another one while this one took too long to load it. */
void SV_TakeOverFrame(void) {
    if (!sv_take.ready || sv_take.failed) return;
    SV_TakeOverCall();
    if (sv_take.goes_on) {
        if (svs.realtime - sv_take.since > BZ_HOST_TURN_MSEC) SV_TakeOverReset();
        return;
    }
    FOR_LOOP(p, MAX_PLAYERS) {
        rejoinSlot_t *slot = &svs.rejoin.players[p];
        if (!slot->moved || slot->client < MAX_CLIENTS || svs.realtime - slot->since <= TAKEOVER_COME_MSEC) continue;
        slot->moved = false, sv_take.missing |= 1u << p;
    }
    if (sv_take.expected && sv_take.missing == sv_take.expected) {
        fprintf(stderr, "SV_TakeOver: none of the others came; the game is not this machine's to go on with\n");
        sv_take.failed = true;
    } else if (sv.loading_released) SV_TakeOverGo();
}

/* Whether this machine's game still waits for the first of the others: as long as it does, another machine may have the
 * game (CL_HandoverYields). */
bool SV_TakeOverAlone(void) {
    if (!sv_take.ready || sv_take.goes_on || !sv_take.expected) return false;
    FOR_LOOP(p, MAX_PLAYERS) if ((sv_take.expected & (1u << p)) && svs.rejoin.players[p].client < MAX_CLIENTS) return false;
    return true;
}

/* Whether this machine took a game over that is not its own to go on with: the client leaves it. */
bool SV_TakeOverFailed(void) { return sv_take.failed; }
