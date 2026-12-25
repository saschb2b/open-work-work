/*
 * sv_handover.c - a LAN game outlives its host, the host's side (docs/architecture/host-migration.md). The machine that
 * hosts a game is its server, so the game used to end for everybody with it. 1.29.2 hands a game over when its host
 * leaves and gives it up when the host is lost; here it goes on in both cases, from a copy of the whole game: an
 * ordinary save (ge->CopyGame) behind a header with what a save does not hold (hostCopy_t), packed and fetched as a
 * multiplayer save is (sv_savexfer.c).
 *
 * For a host that is lost, up to BZ_HOST_KEEPERS guests keep such a copy in memory, a new one every
 * sv_host_copy_seconds, and every guest is told how many there are and which of them it is. Once the host is silent,
 * the first of them goes on from its copy (client/cl_handover.c, sv_takeover.c).
 *
 * When the host's own player leaves, the game stands still and the guest with the lowest player number gets a copy of
 * that moment. Its new server calls this one while it loads and once it is ready. Then the others are told to follow
 * it, and this server closes. A guest that refuses the copy or falls silent is passed over for the next one; when
 * nobody is left the game goes on here, and only the host's second request ends it.
 */
#include "server.h"

#include <stdlib.h>
#include <SDL2/SDL_atomic.h>
#include <SDL2/SDL_thread.h>
#include <zlib.h>

#define HANDOVER_FIRST_COPY_MSEC 30000 // ms of play before the first copy: a game lost sooner is as soon started again
#define HANDOVER_SOON_MSEC 5000 // ms until the next copy once somebody joined, left or came back: the copy names who
                                // is in the game and where, and whoever it names wrongly is waited for in vain
#define HANDOVER_STOP_SHARE 600 // the game stands still for its copies at most 1/600 of the time: a save that takes
                                // 100 ms (measured: 72 to 105) is made every 60 s, one that takes 500 ms every 5 min
#define HANDOVER_TURN_MSEC 60000 // ms one guest has to fetch the copy and load it, although it gives signs of life
#define HANDOVER_FOLLOW_MSEC 5000 // ms this server waits for the others to go; the new host calls the rest itself

/* Where a leaving host's hand-over stands. */
typedef enum {
    HANDOVER_NONE,   /* the host plays */
    HANDOVER_TAKING, /* sv_hand.next fetches the copy or loads it */
    HANDOVER_MOVING, /* it has the game, and the others follow */
    HANDOVER_DONE,   /* this server may close */
} handoverPhase_t;

/* This server's game and who could go on with it. Client indexes are bits; SV_HandoverDrop clears one that leaves. */
static struct {
    handoverPhase_t phase;
    client_t *keepers[BZ_HOST_KEEPERS]; /* who gets the copies, in the order in which they would take over */
    uint32_t holds, declined, tried;    /* has a copy; cannot go on from one; did not take over when it was its turn */
    uint32_t roster;                    /* who was in the game when the next copy was last timed */
    uint32_t next_copy;                 /* svs.realtime; 0 before the first frame of play */
    uint32_t framenum;                  /* sv.framenum of the last look */
    struct { uint8_t count, place; } told[MAX_CLIENTS]; /* HOST_TRANSFER_HOLDERS as each guest last heard it */
    client_t *next;       /* whose turn it is, NULL when it left */
    svStoredFile_t *file; /* the copy of the moment the host left at */
    bool offered;         /* next was offered it */
    uint32_t since;       /* svs.realtime of the turn's or the move's start */
    bool stays, failed;   /* nobody could take over: told to the client once; the next request ends the game */
} sv_hand;

/* The copy being made. The game writes its save between two frames, and only that stops it: reading the file back,
 * packing and deleting it are the thread's. */
static struct {
    SDL_Thread *thread;
    SDL_atomic_t done;
    PATHSTR path;
    hostCopy_t head;
    xferPack_t pack; /* no bytes when it failed */
} sv_copy;

static uint32_t SV_ClientBit(client_t const *cl) { return 1u << (uint32_t)(cl - svs.clients); }

/* A guest in the game that a copy could go to: over the Internet (NA_EOS) the next host would need a room of its own,
 * which it does not make yet (#3032). */
static bool SV_LanGuest(client_t const *cl) {
    return cl->state == cs_spawned && cl->edict && cl->playernum < MAX_PLAYERS && cl->netchan.remote_address.type == NA_IP;
}

/* Whether this game can pass to another machine at all. */
static bool SV_HandoverAllowed(void) {
    if (sv.state != ss_game || !sv.loading_released || !svs.rejoin.game || !Cvar_Integer("sv_host_transfer", 1) ||
        Cvar_Integer("online_mode", 0) || SV_HasExternalControl()) return false;
    /* A co-op campaign's guest plays the host's own player: there is no player left who could go on. */
    FOR_LOOP(i, svs.num_clients) if (svs.clients[i].state >= cs_connected && SV_SeatShared(&svs.clients[i])) return false;
    return true;
}

/* Whether this guest's machine may hold a copy and go on from it. A delayed observer must not see the world as it is
 * now (sv_delay.c); the game refuses who else must not (ge->CanHost). */
static bool SV_HandoverFits(client_t const *cl) {
    return cl && SV_LanGuest(cl) && svs.rejoin.players[cl->playernum].token && !(sv_hand.declined & SV_ClientBit(cl)) &&
           !SV_Delayed(cl) && ge->CanHost(cl->edict);
}

/* The fit guest with the lowest player number, whose bit is not in `skip`; NULL when there is none. */
static client_t *SV_HandoverPick(uint32_t skip) {
    client_t *best = NULL;
    FOR_LOOP(i, svs.num_clients) {
        client_t *cl = &svs.clients[i];
        if (!(skip & SV_ClientBit(cl)) && SV_HandoverFits(cl) && (!best || cl->playernum < best->playernum)) best = cl;
    }
    return best;
}

static void SV_HandoverSay(client_t *cl, hostTransferKind_t kind, uint32_t a, uint32_t b) {
    sizeBuf_t *msg = Netchan_Reliable(&cl->netchan);
    MSG_WriteByte(msg, svc_host_transfer);
    MSG_WriteByte(msg, kind);
    MSG_WriteByte(msg, (int)a);
    MSG_WriteByte(msg, (int)b);
}

/* The host's own player gets a token for its slot as every guest has one, so that it can come back to a game that went
 * on without it. */
static void SV_HandoverHostToken(void) {
    client_t *cl = SV_LocalClient();
    rejoinSlot_t *slot = cl && cl->playernum < MAX_PLAYERS ? &svs.rejoin.players[cl->playernum] : NULL;
    if (!slot || slot->token) return;
    *slot = (rejoinSlot_t){ .token = SV_RandomId(), .lobby_slot = cl->lobby_slot, .client = (uint32_t)(cl - svs.clients),
                            .address = cl->netchan.remote_address };
    strlcpy(slot->name, cl->name, sizeof(slot->name));
    SV_RejoinTell(cl);
}

/* Whether the next host waits for this player: it is in the game, and did not fall silent when it was to host itself. */
static bool SV_HandoverHere(rejoinSlot_t const *slot) {
    client_t const *cl = slot->client < MAX_CLIENTS ? &svs.clients[slot->client] : NULL;
    bool const lost = cl && (sv_hand.tried & SV_ClientBit(cl)) && svs.realtime - cl->lastmessage > BZ_HOST_TURN_MSEC;
    return !slot->away && !lost;
}

static void SV_HandoverHead(hostCopy_t *head) {
    client_t const *local = SV_LocalClient();
    SV_HandoverHostToken();
    *head = (hostCopy_t){ .magic = BZ_HOST_COPY_MAGIC, .size = sizeof(*head), .game = svs.rejoin.game,
                          .host = local ? SV_ClientPlayerNumber(local) : MAX_PLAYERS,
                          .speed = (uint32_t)Cvar_Integer("sv_game_speed", 2), .time = sv.time };
    HostCopy_Build(head->build);
    FOR_LOOP(p, MAX_PLAYERS) {
        rejoinSlot_t const *slot = &svs.rejoin.players[p];
        if (!slot->token || slot->gone) continue;
        hostCopyPlayer_t *row = &head->players[head->count++];
        *row = (hostCopyPlayer_t){ slot->token, slot->address, p, slot->delay, SV_HandoverHere(slot) };
        strlcpy(row->name, slot->name, sizeof(row->name));
    }
}

/* Reads the save back behind its header and packs both; on sv_copy.thread, or in the caller where no thread starts.
 * The CRC-32 is the packed bytes' own: a keeper stores them as they come and unpacks them only to go on from them. */
static int SDLCALL SV_HandoverPack(void *unused) {
    FILE *disk = fopen(sv_copy.path, "rb");
    uint8_t *bytes = NULL;
    long size = 0;
    (void)unused;
    if (disk && !fseek(disk, 0, SEEK_END) && (size = ftell(disk)) > 0 &&
        (unsigned long)size <= BZ_MAPXFER_MAX_SIZE - sizeof(sv_copy.head) && !fseek(disk, 0, SEEK_SET) &&
        (bytes = malloc(sizeof(sv_copy.head) + (size_t)size)) &&
        fread(bytes + sizeof(sv_copy.head), 1, (size_t)size, disk) == (size_t)size) {
        memcpy(bytes, &sv_copy.head, sizeof(sv_copy.head));
        if (SV_XferPack(&sv_copy.pack, bytes, (uint32_t)(sizeof(sv_copy.head) + (size_t)size)))
            sv_copy.pack.crc = (uint32_t)crc32(crc32(0, NULL, 0), sv_copy.pack.bytes, sv_copy.pack.size);
    } else
        fprintf(stderr, "SV_Handover: cannot read back %s (%ld bytes)\n", sv_copy.path, size);
    free(bytes);
    if (disk) fclose(disk);
    remove(sv_copy.path);
    SDL_AtomicSet(&sv_copy.done, 1);
    return 0;
}

/* Has the game write itself down and starts packing that; false (logged) when it could not. `stop` is how long the
 * game stood still for it, in milliseconds. */
static bool SV_HandoverSave(bool thread, double *stop) {
    double const start = Com_MonotonicMilliseconds();
    FS_UserPath("host-copy.tmp", sv_copy.path, sizeof(sv_copy.path));
    SV_HandoverHead(&sv_copy.head);
    sv_copy.pack = (xferPack_t){ 0 };
    if (!ge->CopyGame(sv_copy.path)) {
        fprintf(stderr, "SV_Handover: the game could not be copied to %s\n", sv_copy.path);
        remove(sv_copy.path);
        return false;
    }
    *stop = Com_MonotonicMilliseconds() - start;
    SDL_AtomicSet(&sv_copy.done, 0);
    sv_copy.thread = thread ? SDL_CreateThread(SV_HandoverPack, "host-copy", NULL) : NULL;
    if (!sv_copy.thread) SV_HandoverPack(NULL); /* no thread on this platform: at once */
    return true;
}

/* The finished copy with one reference, the caller's; NULL when none is ready or it failed. `wait` for one under way. */
static svStoredFile_t *SV_HandoverPacked(bool wait) {
    if (sv_copy.thread && (wait || SDL_AtomicGet(&sv_copy.done))) SDL_WaitThread(sv_copy.thread, NULL), sv_copy.thread = NULL;
    if (sv_copy.thread || !sv_copy.pack.bytes) return NULL;
    svStoredFile_t *file = SV_KeepPack(GAME_STORAGE_HOST_COPY, "the game", &sv_copy.pack);
    sv_copy.pack = (xferPack_t){ 0 };
    return file;
}

/* Tells each guest how many hold a copy and its own place among them, when that changed. It is all they need to agree
 * on who goes on once the host is silent. */
static void SV_HandoverTell(void) {
    uint32_t count = 0;
    client_t const *order[BZ_HOST_KEEPERS] = { 0 };
    FOR_LOOP(k, BZ_HOST_KEEPERS)
        if (sv_hand.keepers[k] && (sv_hand.holds & SV_ClientBit(sv_hand.keepers[k]))) order[count++] = sv_hand.keepers[k];
    FOR_LOOP(i, svs.num_clients) {
        client_t *cl = &svs.clients[i];
        uint32_t place = 0;
        if (!SV_LanGuest(cl)) continue;
        while (place < count && order[place] != cl) place++;
        if (sv_hand.told[i].count == count && sv_hand.told[i].place == place) continue;
        sv_hand.told[i].count = (uint8_t)count, sv_hand.told[i].place = (uint8_t)place;
        SV_HandoverSay(cl, HOST_TRANSFER_HOLDERS, count, place);
    }
}

/* Whoever keeps copies goes on keeping them, so the order in which they would take over stands; a free place goes to
 * the lowest player number left. */
static void SV_HandoverKeepers(void) {
    uint32_t count = 0, chosen = 0;
    FOR_LOOP(k, BZ_HOST_KEEPERS) {
        client_t *cl = sv_hand.keepers[k];
        if (SV_HandoverFits(cl)) sv_hand.keepers[count++] = cl, chosen |= SV_ClientBit(cl);
    }
    for (; count < BZ_HOST_KEEPERS; count++) {
        client_t *cl = sv_hand.keepers[count] = SV_HandoverPick(chosen);
        if (cl) chosen |= SV_ClientBit(cl);
    }
    sv_hand.holds &= chosen;
}

/* Offers the copy to every keeper that is not still fetching something: the last copy over a slow link, or its save. */
static void SV_HandoverOffer(svStoredFile_t *file) {
    gameStorageKind_t kind;
    FOR_LOOP(k, BZ_HOST_KEEPERS) {
        client_t *cl = sv_hand.keepers[k];
        if (SV_HandoverFits(cl) && !SV_OfferPending(cl, &kind)) SV_OfferFile(cl, file);
    }
    SV_ReleaseFile(file);
}

/* The copies for a host that is lost, in a frame that ran the game: what is left of its 100 ms holds the save. */
static void SV_HandoverCopies(void) {
    uint32_t const seconds = (uint32_t)MAX(Cvar_Integer("sv_host_copy_seconds", 60), 0);
    uint32_t roster = 0;
    svStoredFile_t *file;
    double stop = 0;

    if (sv.framenum == sv_hand.framenum) return;
    sv_hand.framenum = sv.framenum;
    if ((file = SV_HandoverPacked(false))) SV_HandoverOffer(file);
    if (!SV_HandoverAllowed() || !seconds) {
        memset(sv_hand.keepers, 0, sizeof(sv_hand.keepers)), sv_hand.holds = 0; /* their copies are of no use any more */
        return;
    }
    FOR_LOOP(i, svs.num_clients) if (SV_LanGuest(&svs.clients[i])) roster |= 1u << i;
    if (!sv_hand.next_copy) sv_hand.next_copy = svs.realtime + HANDOVER_FIRST_COPY_MSEC, sv_hand.roster = roster;
    if (roster != sv_hand.roster) sv_hand.next_copy = MIN(sv_hand.next_copy, svs.realtime + HANDOVER_SOON_MSEC);
    sv_hand.roster = roster;
    if (svs.realtime < sv_hand.next_copy || sv_copy.thread) return;
    SV_HandoverKeepers();
    sv_hand.next_copy = svs.realtime + MAX(seconds * 1000, (uint32_t)HANDOVER_SOON_MSEC);
    if (!sv_hand.keepers[0] || !SV_HandoverSave(true, &stop)) return;
    sv_hand.next_copy = svs.realtime + MAX(seconds * 1000, (uint32_t)(stop * HANDOVER_STOP_SHARE));
    fprintf(stderr, "SV_Handover: copied the game at %u ms in %.0f ms\n", (unsigned)sv.time, stop);
}

/* The turn's guest gets the copy of the moment the host left, once it has fetched what it was offered before. */
static void SV_HandoverGive(void) {
    gameStorageKind_t kind;
    if (sv_hand.offered || (SV_OfferPending(sv_hand.next, &kind) && kind != GAME_STORAGE_HOST_COPY)) return;
    SV_OfferFile(sv_hand.next, sv_hand.file);
    SV_HandoverSay(sv_hand.next, HOST_TRANSFER_TAKE, 0, 0);
    sv_hand.offered = true;
}

/* The next guest's turn to take over, false when nobody is left. Each turn has its own copy of the same moment, for it
 * names who is here: the next host would wait half a minute for one that failed before it. */
static bool SV_HandoverTurn(void) {
    client_t const *local = SV_LocalClient();
    client_t *next = SV_HandoverPick(sv_hand.tried);
    double stop = 0;
    SV_ReleaseFile(sv_hand.file);
    sv_hand.file = NULL;
    if (!next || !local || !SV_HandoverSave(false, &stop) || !(sv_hand.file = SV_HandoverPacked(true))) return false;
    fprintf(stderr, "SV_Handover: copied the game at %u ms in %.0f ms\n", (unsigned)sv.time, stop);
    sv_hand.phase = HANDOVER_TAKING, sv_hand.next = next, sv_hand.offered = false, sv_hand.since = svs.realtime;
    fprintf(stderr, "SV_Handover: the host leaves at %u ms, %s takes over\n", (unsigned)sv.time, next->name);
    ge->HostTransfer(HOST_LEAVES, next->playernum, SV_ClientPlayerNumber(local));
    SV_HandoverGive();
    return true;
}

/* Nobody could take over: the game goes on here. The time it stood still must not become frames to catch up on. */
static void SV_HandoverStay(void) {
    client_t const *local = SV_LocalClient();
    fprintf(stderr, "SV_Handover: nobody could take the game over; it goes on here\n");
    sv_hand.phase = HANDOVER_NONE, sv_hand.next = NULL, sv_hand.stays = sv_hand.failed = true;
    sv.next_frame_msec = svs.realtime;
    ge->HostTransfer(HOST_STAYS, local ? SV_ClientPlayerNumber(local) : MAX_PLAYERS, 0);
}

/* Passes over a guest that refused the copy, left, or gave no sign for too long: while it fetches, its client's packets
 * are the signs, and then its server's calls (SV_HandoverCalled). */
static void SV_HandoverWatch(void) {
    client_t const *next = sv_hand.next;
    if (SV_HandoverFits(next) && svs.realtime - next->lastmessage <= BZ_HOST_TURN_MSEC &&
        svs.realtime - sv_hand.since <= HANDOVER_TURN_MSEC) {
        SV_HandoverGive();
        return;
    }
    fprintf(stderr, "SV_Handover: %s did not take over\n", next ? next->name : "a player who left");
    if (next) sv_hand.tried |= SV_ClientBit(next);
    if (!SV_HandoverTurn()) SV_HandoverStay();
}

static void SV_HandoverFollow(void) {
    FOR_LOOP(i, svs.num_clients) {
        client_t const *cl = &svs.clients[i];
        if (cl != sv_hand.next && cl->state >= cs_connected && cl->netchan.remote_address.type != NA_LOOPBACK &&
            svs.realtime - sv_hand.since < HANDOVER_FOLLOW_MSEC) return;
    }
    sv_hand.phase = HANDOVER_DONE;
}

/* After each server frame. */
void SV_HandoverFrame(void) {
    SV_TakeOverFrame();
    if (sv.state != ss_game) return;
    if (sv_hand.phase == HANDOVER_TAKING) SV_HandoverWatch();
    else if (sv_hand.phase == HANDOVER_MOVING) SV_HandoverFollow();
    else if (sv_hand.phase == HANDOVER_NONE) SV_HandoverCopies();
    SV_HandoverTell();
}

/* The host's own player leaves (SESSION_LEAVE_GAME). The client asks before each of its frames until it may go. */
handoverStep_t SV_HandoverLeave(void) {
    Com_ServerWorkerJoin(); /* main-thread callers wait for a running server frame (common/main.c) */
    if (sv_hand.phase == HANDOVER_DONE) return HANDOVER_GO;
    if (sv_hand.phase != HANDOVER_NONE) return HANDOVER_WAIT;
    if (sv_hand.stays) return sv_hand.stays = false, HANDOVER_STAY;
    sv_hand.tried = 0;
    if (sv_hand.failed || !SV_HandoverAllowed()) return HANDOVER_GO;
    SV_ReleaseFile(SV_HandoverPacked(true)); /* the copy under way is older than the one made now */
    return SV_HandoverTurn() ? HANDOVER_WAIT : HANDOVER_GO;
}

/* While the game passes on it stands still here (SV_FrameInternal), and no player's command reaches it. */
bool SV_HandoverHolds(void) { return sv_hand.phase != HANDOVER_NONE; }

/* The others are leaving for the new host: that is no lost connection. */
bool SV_HandoverMoved(void) { return sv_hand.phase == HANDOVER_MOVING || sv_hand.phase == HANDOVER_DONE; }

/* A guest has the copy it was offered, or will not go on from it: its option is off, or its program differs. */
void SV_HandoverAnswer(client_t *client, bool holds) {
    fprintf(stderr, "SV_Handover: %s %s\n", client->name, holds ? "holds a copy of the game" : "does not take a copy of the game");
    if (holds) sv_hand.holds |= SV_ClientBit(client);
    else sv_hand.holds &= ~SV_ClientBit(client), sv_hand.declined |= SV_ClientBit(client);
}

/* "hosting" from the machine whose turn it is: its text is the host's own token, which only the copy names, and
 * whether the game runs there. */
void SV_HandoverCalled(uint32_t player, cstring_t text) {
    client_t const *local = SV_LocalClient();
    unsigned long long token;
    unsigned ready;
    if (sv_hand.phase != HANDOVER_TAKING || !sv_hand.next || sv_hand.next->playernum != player || !local || !text ||
        sscanf(text, "%llx %u", &token, &ready) != 2 || !token ||
        token != svs.rejoin.players[SV_ClientPlayerNumber(local)].token) return;
    sv_hand.next->lastmessage = svs.realtime;
    if (!ready) return;
    fprintf(stderr, "SV_Handover: %s has the game; the others follow\n", sv_hand.next->name);
    FOR_LOOP(i, svs.num_clients) {
        client_t *cl = &svs.clients[i];
        if (cl != sv_hand.next && cl->state >= cs_connected && cl->netchan.remote_address.type == NA_IP)
            SV_HandoverSay(cl, HOST_TRANSFER_MOVED, player, 0);
    }
    sv_hand.phase = HANDOVER_MOVING, sv_hand.since = svs.realtime;
}

/* A client is gone: the next one at its index is somebody else. */
void SV_HandoverDrop(client_t const *client) {
    uint32_t const i = (uint32_t)(client - svs.clients), bit = 1u << i;
    FOR_LOOP(k, BZ_HOST_KEEPERS) if (sv_hand.keepers[k] == client) sv_hand.keepers[k] = NULL;
    sv_hand.holds &= ~bit, sv_hand.declined &= ~bit, sv_hand.tried &= ~bit;
    memset(&sv_hand.told[i], 0, sizeof(sv_hand.told[i]));
    if (sv_hand.next == client) sv_hand.next = NULL;
}

/* Another game or none: nobody goes on with this one. */
void SV_HandoverReset(void) {
    SV_ReleaseFile(SV_HandoverPacked(true));
    SV_ReleaseFile(sv_hand.file);
    memset(&sv_hand, 0, sizeof(sv_hand));
    SV_TakeOverReset();
}
