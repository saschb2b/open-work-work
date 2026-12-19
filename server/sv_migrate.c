/*
 * sv_migrate.c - PROTOTYPE for issue #2936 (host migration), never to be merged as it is.
 *
 * hm_exit     the host stops the game, writes a multiplayer save, sends it to the next host with the game's id and
 *             the players' tokens, tells the others where to go and quits.
 * hm_standby  the same copy, but the host plays on: what a save every so often would leave with the next host.
 * hm_takeover run by the next host: loads the copy as a multiplayer load lobby does, then restores the game's id and
 *             tokens, so the others come back through the rejoin that exists.
 *
 * HACK: the messages are unacknowledged out-of-band text, the tokens go to the next host in the clear, and the lowest
 * player number takes over whatever its connection is. Every "HM t=" line carries the machine's monotonic clock, which
 * all instances on one PC share.
 */
#include "server.h"
#ifdef _WIN32
#include <winsock2.h> /* htons; before windows.h, as everywhere in this unity build */
#else
#include <arpa/inet.h>
#endif
#include <zlib.h>

#define HM_SAVE "hm-handover"     // the raw multiplayer save
#define HM_PACKED "hm-handover-z" // the same, deflated at level 1 for the transfer
#define HM_LOAD_MSEC 15000 // ms; a next host that has not started the game by then is given up; the slowest load measured took 6 s

static struct {
    client_t *next;  /* the client that takes over; NULL while nothing is handed over */
    bool leaving;    /* hm_exit: this host goes once the next one runs the game */
    netadr_t to;       /* the next host's server address, from its hm_ready */
    uint32_t deadline; /* svs.realtime by which it must say hm_running; 0 while it has no copy yet */
    uint32_t tried;    /* clients, by index, that failed to take over */
    uint32_t frames; /* game frames to time after a takeover; the first may run before the pause for the others */
} sv_hm;

#define HM_LOG(...) (fprintf(stderr, "HM t=%.1f ", Com_MonotonicMilliseconds()), fprintf(stderr, __VA_ARGS__))

/* Copies a save to or from its deflated form. */
static bool SV_HmPack(cstring_t from, cstring_t to, bool pack) {
    static uint8_t bytes[1u << 16];
    PATHSTR in, out;
    int got = 0;
    FS_MultiplayerSavePath(from, in, sizeof(in));
    FS_MultiplayerSavePath(to, out, sizeof(out));
    FILE *raw = fopen(pack ? in : out, pack ? "rb" : "wb");
    gzFile z = gzopen(pack ? out : in, pack ? "wb1" : "rb");
    bool ok = raw && z;
    while (ok && (got = pack ? (int)fread(bytes, 1, sizeof(bytes), raw) : gzread(z, bytes, sizeof(bytes))) > 0)
        ok = pack ? gzwrite(z, bytes, (unsigned)got) == got : fwrite(bytes, 1, (size_t)got, raw) == (size_t)got;
    ok &= got == 0;
    if (raw) ok &= !fclose(raw);
    if (z) ok &= gzclose(z) == Z_OK;
    if (!ok) fprintf(stderr, "HM: cannot %s %s\n", pack ? "pack" : "unpack", from);
    return ok;
}

/* The playing remote client with the lowest map player number: every machine can work out the same one. */
static client_t *SV_HmSuccessor(void) {
    client_t *best = NULL;
    FOR_LOOP(i, svs.num_clients) {
        client_t *cl = &svs.clients[i];
        if (cl->state != cs_spawned || cl->netchan.remote_address.type != NA_IP || cl->playernum >= MAX_PLAYERS) continue;
        if (sv_hm.tried & (1u << i)) continue;
        if (svs.lobby.slots[MIN(cl->lobby_slot, MAX_PLAYERS - 1)].team == LOBBY_TEAM_OBSERVER) continue;
        if (!best || cl->playernum < best->playernum) best = cl;
    }
    return best;
}

static void SV_HmHandOver(bool leaving) {
    char roster[1000];
    size_t used = 0;
    Com_ServerWorkerJoin();
    if (sv.state != ss_game || !(sv_hm.next = SV_HmSuccessor())) {
        fprintf(stderr, "HM: no player to hand the game to\n");
        return;
    }
    sv_hm.leaving = leaving;
    HM_LOG("host: %s at game time %u, next host is player %u\n", leaving ? "leaving" : "copying", (unsigned)sv.time,
           (unsigned)sv_hm.next->playernum);
    if (leaving) SV_SetPaused(true);
    SV_SaveNamed(HM_SAVE, true);
    HM_LOG("host: saved\n");
    if (!SV_HmPack(HM_SAVE, HM_PACKED, true)) return;
    HM_LOG("host: packed\n");
    /* header: the game, the next host's player, the leaver's player; then a row per player with a token */
    used = (size_t)snprintf(roster, sizeof(roster), "hm_roster %016llx %u %u\n", (unsigned long long)svs.rejoin.game,
                            (unsigned)sv_hm.next->playernum, (unsigned)SV_ClientPlayerNumber(&svs.clients[0]));
    FOR_LOOP(i, MAX_PLAYERS) {
        rejoinSlot_t const *slot = &svs.rejoin.players[i];
        if (!slot->token || slot->gone || used >= sizeof(roster)) continue;
        used += (size_t)snprintf(roster + used, sizeof(roster) - used, "%u %016llx %u %s\n", (unsigned)i,
                                 (unsigned long long)slot->token, (unsigned)slot->lobby_slot, slot->name);
    }
    if (used >= sizeof(roster)) fprintf(stderr, "HM: the roster was cut short\n");
    Netchan_OutOfBandPrint(NS_SERVER, sv_hm.next->netchan.remote_address, "%s", roster);
    SV_SendStorage(GAME_STORAGE_MULTIPLAYER_SAVE, HM_PACKED, 1u << (uint32_t)(sv_hm.next - svs.clients));
}

static void SV_HmExit_f(void) { SV_HmHandOver(true); }
static void SV_HmStandby_f(void) { SV_HmHandOver(false); }

/* Sends every guest but the next host `what` and the next host's address. */
static void SV_HmTellOthers(cstring_t what) {
    FOR_LOOP(i, svs.num_clients) {
        client_t const *cl = &svs.clients[i];
        if (cl->state < cs_connected || cl->netchan.remote_address.type != NA_IP || cl == sv_hm.next) continue;
        Netchan_OutOfBandPrint(NS_SERVER, cl->netchan.remote_address, "%s %s", what, NET_AdrToString(&sv_hm.to));
    }
}

/* "hm_ready <port>" from the next host: it holds the copy and listens on that port. */
void SV_HmReady_f(client_t *client, int argc, cstring_t *argv) {
    netadr_t to;
    if (!client || client != sv_hm.next || argc < 2) return;
    to = client->netchan.remote_address;
    to.port = htons((unsigned short)atoi(argv[1]));
    HM_LOG("host: next host ready at %s\n", NET_AdrToString(&to));
    sv_hm.to = to;
    if (!sv_hm.leaving) { SV_HmTellOthers("hm_spare"); return; }
    /* Fix: the first version told the others and quit here. A next host that died while it loaded took the game with
     * it (hand.py double): this host stays, paused, until the next one runs the game. */
    sv_hm.deadline = svs.realtime + HM_LOAD_MSEC;
    Netchan_OutOfBandPrint(NS_SERVER, client->netchan.remote_address, "hm_go");
}

/* "hm_running" from the next host's server: the game goes on there. */
void SV_HmRunning(netadr_t const *from) {
    if (!sv_hm.leaving || !sv_hm.deadline || !NET_CompareAdr(from, &sv_hm.to)) return;
    HM_LOG("host: the next host runs the game\n");
    SV_HmTellOthers("hm_moved");
    HM_LOG("host: gone\n");
    Cbuf_AddText("quit\n");
}

/* Every server frame of a leaving host, paused or not: a next host that dropped before it had the copy, or did not start
 * the game in time, is passed over for the next one. With nobody left this host resumes its own game. */
void SV_HmHostFrame(void) {
    if (!sv_hm.leaving || !(sv_hm.deadline ? svs.realtime > sv_hm.deadline : sv_hm.next->state != cs_spawned)) return;
    HM_LOG("host: the next host did not take over\n");
    sv_hm.tried |= 1u << (uint32_t)(sv_hm.next - svs.clients);
    sv_hm.leaving = false, sv_hm.deadline = 0;
    if (SV_HmSuccessor()) { SV_HmHandOver(true); return; }
    SV_SetPaused(false);
    HM_LOG("host: goes on, nobody can take over\n");
}

/* The next host's lobby, as the LAN load lobby would author it: the saved rows, this machine's player on its own, the
 * leaver's row Open (it has left at the first frame), the others Human and empty until they rejoin. */
bool SV_HmLobby(cstring_t roster, PATHSTR map) {
    static saveLobby_t lobby;
    unsigned self = MAX_PLAYERS, left = MAX_PLAYERS;
    unsigned long long game;
    HM_LOG("next host: taking over\n");
    if (sscanf(roster, "hm_roster %llx %u %u", &game, &self, &left) != 3) return false;
    if (!SV_HmPack(HM_PACKED, HM_SAVE, false) || !SV_ReadMultiplayerSave(HM_SAVE, &lobby)) return false;
    HM_LOG("next host: unpacked\n");
    SV_StartLobby(lobby.map);
    if (sv.state != ss_lobby) return false;
    svs.lobby.options = lobby.options;
    svs.lobby.slot_count = lobby.count;
    FOR_LOOP(i, lobby.count) {
        svs.lobby.slots[i] = lobby.slots[i];
        if (lobby.slots[i].map_player == left) svs.lobby.slots[i].type = LOBBY_SLOT_OPEN;
    }
    FOR_LOOP(i, lobby.count) if (lobby.slots[i].map_player == self) SV_LobbyAssignClientToSlot(0, i);
    strlcpy(svs.lobby.load, HM_SAVE, sizeof(svs.lobby.load));
    strlcpy(map, lobby.map, sizeof(PATHSTR));
    return true;
}

/* After the load: the game keeps its id and the others their tokens, so each rejoins as after a lost connection. */
void SV_HmTokens(cstring_t roster) {
    unsigned self = MAX_PLAYERS, left = MAX_PLAYERS, player, row;
    unsigned long long game, token;
    UINAME name;
    if (sv.state != ss_game || sscanf(roster, "hm_roster %llx %u %u", &game, &self, &left) != 3) return;
    svs.rejoin.game = game;
    for (cstring_t line = strchr(roster, '\n'); line && line[1]; line = strchr(line + 1, '\n')) {
        if (sscanf(line + 1, "%u %llx %u %79[^\n]", &player, &token, &row, name) != 4 || player >= MAX_PLAYERS ||
            player == self || player == left) continue;
        rejoinSlot_t *slot = &svs.rejoin.players[player];
        *slot = (rejoinSlot_t){ .token = token, .lobby_slot = row, .client = MAX_CLIENTS, .since = svs.realtime, .away = true };
        strlcpy(slot->name, name, sizeof(slot->name));
        ge->PlayerConnection(player, PLAYER_CONNECTION_LOST, 10);
    }
    HM_LOG("next host: running at game time %u\n", (unsigned)sv.time);
    sv_hm.frames = 20;
}

/* Times the first game frames after a takeover: the pause ends with the first one that follows everybody's return. */
void SV_HmFrame(void) {
    if (!sv_hm.frames) return;
    sv_hm.frames--;
    HM_LOG("next host: game frame at %u\n", (unsigned)sv.time);
}

/* hm_send <name>: offers a multiplayer save this host already has to every guest, to time the existing transfer. */
static void SV_HmSend_f(void) {
    HM_LOG("host: offering %s\n", Cmd_Argv(1));
    SV_SendStorage(GAME_STORAGE_MULTIPLAYER_SAVE, Cmd_Argv(1), ~0u);
}

/* hm_pack <name> <to>: the deflated copy of a save, as a hand-over sends it. */
static void SV_HmPack_f(void) {
    HM_LOG("host: packing %s\n", Cmd_Argv(1));
    if (SV_HmPack(Cmd_Argv(1), Cmd_Argv(2), true)) HM_LOG("host: packed %s\n", Cmd_Argv(1));
}

void SV_HmAddCommands(void) {
    Cmd_AddCommand("hm_send", SV_HmSend_f);
    Cmd_AddCommand("hm_pack", SV_HmPack_f);
    Cmd_AddCommand("hm_exit", SV_HmExit_f);
    Cmd_AddCommand("hm_standby", SV_HmStandby_f);
}
