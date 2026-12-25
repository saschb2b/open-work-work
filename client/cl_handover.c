/*
 * cl_handover.c - a LAN game outlives its host, the guest's side (docs/architecture/host-migration.md). The host gives
 * some of its guests a copy of the whole game and tells everyone who has one (server/sv_handover.c). This machine keeps
 * its copy in memory, packed as it came: it shows the whole map, so it is no save that the player could open, and it is
 * gone with the game. Then one of three things happens.
 *
 * - The host leaves and names this machine (HOST_TRANSFER_TAKE): it goes on from the copy of that moment.
 * - The host is lost: the machines with a copy go on from theirs in the order the host gave them. Each of them waits
 *   until it heard nothing of the one before it for BZ_HOST_TURN_MSEC.
 * - Another machine goes on with the game. Its server calls this client ("hosting", server/sv_takeover.c), and once the
 *   game stands there this client follows as in a rejoin. The call names this player's own token, which only a copy of
 *   the game holds.
 *
 * Each of them leads through a loading screen. Only this client knows its control groups, so it keeps them over that.
 */

#include "client.h"
#include "common/host_transfer.h"
#include "common/server_api.h"

#include <zlib.h>

#define HANDOVER_UNPACK_BYTES (64 * 1024) // bytes of the save unpacked at a time

/* What this machine does about the game next. */
typedef enum {
    HANDOVER_NOTHING,
    HANDOVER_TAKE,   /* go on with it here */
    HANDOVER_FOLLOW, /* go to the machine that called */
} handoverMove_t;

/* What this machine knows of the game's future: CL_HandoverReset forgets it when the session ends. Times are
 * CL_RealTime()'s. */
static struct {
    uint8_t *copy;           /* the last whole copy, packed; NULL for none */
    uint32_t size, raw;      /* its bytes, and what they unpack to */
    bool newest;             /* it is the copy offered last, not one from before */
    bool takes;              /* the host leaves, and waits for this machine to go on from the copy offered last */
    uint32_t hosts;          /* 1 + this machine's player once it took the game over; 0 before */
    bool lost;               /* the host has been silent for too long, since lost_at */
    uint32_t lost_at;
    uint32_t holders, place; /* how many guests have a copy, and this one's place among them (HOST_TRANSFER_HOLDERS) */
    uint32_t moved;          /* 1 + the player whose machine the host gave the game to; 0 while it has it itself */
    struct {
        bool heard, ready;   /* it called; the game stands there */
        uint32_t player, at; /* its map player, and when it called last */
        netadr_t address;    /* its server */
    } caller;                /* a machine that goes on with the game */
    void *groups;            /* cl.groups from before the move, until the first snapshot after it */
} cl_hand;

void CL_HandoverReset(void) {
    SAFE_DELETE(cl_hand.copy, MemFree);
    SAFE_DELETE(cl_hand.groups, MemFree);
    memset(&cl_hand, 0, sizeof(cl_hand));
}

/* The host offers a copy of the game (CL_ParseSaveOffer): whether this player's machine may go on from one. The copy
 * from before is of no use to a host that leaves and waits for this one to be fetched. */
bool CL_HandoverWants(void) {
    cl_hand.newest = false;
    return Cvar_Integer("sv_host_transfer", 1) != 0;
}

/* This machine's player in a copied game: the one whose token it holds; NULL for none. */
static hostCopyPlayer_t const *CL_HandoverSelf(hostCopy_t const *head) {
    clRejoin_t own;
    char token[17];
    if (!CL_RejoinCurrent(&own)) return NULL;
    FOR_LOOP(i, head->count) {
        snprintf(token, sizeof(token), "%016llx", (unsigned long long)head->players[i].token);
        if (!strcmp(token, own.token)) return &head->players[i];
    }
    return NULL;
}

/* Unpacks the copy: its header and, given a file, the save behind it. False when it is not whole or not one that this
 * program can go on from. No more is written than the host announced. */
static bool CL_HandoverUnpack(hostCopy_t *head, FILE *save) {
    static uint8_t out[HANDOVER_UNPACK_BYTES]; /* the main thread's alone */
    z_stream unpack = { .next_in = cl_hand.copy, .avail_in = cl_hand.size };
    uint32_t left = cl_hand.raw;
    int err;
    bool ok;

    if (!cl_hand.copy || left <= sizeof(*head) || inflateInit(&unpack) != Z_OK) return false;
    unpack.next_out = (Bytef *)head, unpack.avail_out = sizeof(*head);
    err = inflate(&unpack, Z_NO_FLUSH);
    ok = (err == Z_OK || err == Z_STREAM_END) && !unpack.avail_out && HostCopy_Fits(head);
    left -= sizeof(*head);
    while (ok && save && err == Z_OK) {
        unpack.next_out = out, unpack.avail_out = sizeof(out);
        err = inflate(&unpack, Z_NO_FLUSH);
        uint32_t const got = sizeof(out) - unpack.avail_out;
        ok = (err == Z_OK || err == Z_STREAM_END) && got <= left && fwrite(out, 1, got, save) == got;
        left -= got;
    }
    inflateEnd(&unpack);
    return ok && (!save || (err == Z_STREAM_END && !left));
}

/* The copy offered last is here, packed, and is this module's now (CL_CopyTransferPiece). Whether this machine can go
 * on from it: the host counts only on those that say so. */
bool CL_HandoverCopy(uint8_t *bytes, uint32_t size, uint32_t raw) {
    hostCopy_t head;
    SAFE_DELETE(cl_hand.copy, MemFree);
    cl_hand.copy = bytes, cl_hand.size = size, cl_hand.raw = raw;
    if (CL_HandoverUnpack(&head, NULL) && CL_HandoverSelf(&head)) return cl_hand.newest = true;
    fprintf(stderr, "CL_Handover: this program cannot go on from the host's copy of the game\n");
    SAFE_DELETE(cl_hand.copy, MemFree);
    return false;
}

/* svc_host_transfer [byte hostTransferKind_t] [byte] [byte]; live is false where the message is only read (a replay
 * being watched). */
void CL_ParseHostTransfer(sizeBuf_t *msg, bool live) {
    uint32_t const kind = (uint32_t)MSG_ReadByte(msg), a = (uint32_t)MSG_ReadByte(msg), b = (uint32_t)MSG_ReadByte(msg);
    if (!live) return;
    switch (kind) {
    case HOST_TRANSFER_HOLDERS:
        cl_hand.holders = a, cl_hand.place = b;
        break;
    case HOST_TRANSFER_TAKE:
        cl_hand.takes = true;
        break;
    case HOST_TRANSFER_MOVED:
        cl_hand.moved = a + 1, cl_hand.takes = false; /* the host did not wait for this machine */
        break;
    default:
        fprintf(stderr, "CL_ParseHostTransfer: unknown kind %u\n", (unsigned)kind);
        break;
    }
}

/* The host gave the game to another machine: its own server closing is no news (svc_disconnect). */
bool CL_HandoverMoved(void) { return cl_hand.moved != 0; }

/* "hosting" from the server that goes on with the game or loads it for that; text is "<token> <ready>". Only a guest
 * that is still in that game listens, and a machine that took it over itself: when nobody comes to it, the others are
 * where the call comes from. */
void CL_HandoverCall(netadr_t const *from, uint32_t player, cstring_t text) {
    clRejoin_t own;
    char token[17];
    unsigned ready;
    if (!cl_hand.hosts && (cls.state < ca_connected || cls.netchan.remote_address.type != NA_IP)) return;
    if (sscanf(text, "%16[0-9a-f] %u", token, &ready) != 2 || !CL_RejoinCurrent(&own) || strcmp(token, own.token)) return;
    if (!cl_hand.caller.heard || cl_hand.caller.player != player)
        fprintf(stderr, "CL_Handover: player %u's machine takes the game over at %s\n", (unsigned)player, NET_AdrToString(from));
    cl_hand.caller.heard = true, cl_hand.caller.ready = ready != 0;
    cl_hand.caller.player = player, cl_hand.caller.at = CL_RealTime(), cl_hand.caller.address = *from;
}

/* The host has been silent for too long (CL_HostTimedOut), or `silent` is false. Whether the game may still go on, so
 * that this session is not over: until every holder's turn has passed, and one more for the last one's calls. */
bool CL_HandoverLost(bool silent) {
    uint32_t const now = CL_RealTime();
    uint32_t since;
    if (!silent) return cl_hand.lost = false;
    if (!cl_hand.lost) {
        if (cls.netchan.remote_address.type != NA_IP || (!cl_hand.holders && !cl_hand.moved)) return false;
        fprintf(stderr, "CL_Handover: the host is lost at %d ms; %u machines have a copy of the game\n",
                cl.frame.servertime, (unsigned)cl_hand.holders);
        cl_hand.lost = true, cl_hand.takes = false, cl_hand.lost_at = now;
        /* A call from before is another move's: this host's own when it took the game over, or a machine's that failed
         * to. It is no next host that fell silent, for which it would be this machine's turn at once. */
        if (now - cl_hand.caller.at >= BZ_HOST_TURN_MSEC) memset(&cl_hand.caller, 0, sizeof(cl_hand.caller));
    }
    since = cl_hand.caller.heard ? MAX(cl_hand.caller.at, cl_hand.lost_at) : cl_hand.lost_at;
    return now - since < (cl_hand.holders + 1) * BZ_HOST_TURN_MSEC;
}

/* What to do now. A machine that heard another one take a lost host's game over leaves it to that one until it has been
 * silent for a turn as well. */
static handoverMove_t CL_HandoverNext(void) {
    uint32_t const now = CL_RealTime();
    bool const calls = cl_hand.caller.heard && now - cl_hand.caller.at < BZ_HOST_TURN_MSEC;

    if (cls.state < ca_connected || cls.netchan.remote_address.type != NA_IP) return HANDOVER_NOTHING;
    if (cl_hand.takes && cl_hand.newest) return HANDOVER_TAKE;
    if (calls && cl_hand.caller.ready && (cl_hand.lost || cl_hand.moved == cl_hand.caller.player + 1)) return HANDOVER_FOLLOW;
    if (!cl_hand.lost || cl_hand.moved || calls || !cl_hand.copy || cl_hand.place >= cl_hand.holders ||
        !Cvar_Integer("sv_host_transfer", 1)) return HANDOVER_NOTHING;
    return cl_hand.caller.heard || now - cl_hand.lost_at >= cl_hand.place * BZ_HOST_TURN_MSEC ? HANDOVER_TAKE : HANDOVER_NOTHING;
}

static void *CL_HandoverGroups(void) {
    void *groups = MemAlloc(sizeof(cl.groups));
    memcpy(groups, cl.groups, sizeof(cl.groups));
    return groups;
}

/* The first snapshot after a move: the game's entities still have the same numbers. */
void CL_HandoverArrived(void) {
    if (!cl_hand.groups) return;
    memcpy(cl.groups, cl_hand.groups, sizeof(cl.groups));
    SAFE_DELETE(cl_hand.groups, MemFree);
}

/* The session gave way to one that did not come about: the disconnect notice, which a session that has already ended does
 * not bring up any more. */
static void CL_HandoverNotice(cstring_t reason) {
    cls.state = ca_connecting;
    CL_Disconnect(reason, true);
    SV_Shutdown();
}

/* Goes to the machine that has the game now, whose address rejoin.txt gets as well: a Rejoin finds the game there. */
static void CL_HandoverFollow(void) {
    void *groups = CL_HandoverGroups();
    clRejoin_t own;
    CL_RejoinCurrent(&own); /* the call was for its token */
    snprintf(own.host, sizeof(own.host), "%s", NET_AdrToString(&cl_hand.caller.address));
    CL_RejoinStore(&own);
    CL_DisconnectInternal("The game goes on at another machine.", false, false);
    if (CL_ConnectRejoin(own.host, PORT_SERVER, &own)) {
        cl_hand.groups = groups;
        return;
    }
    MemFree(groups);
    CL_HandoverNotice("The machine that has the game now cannot be reached.");
}

/* The copy as a file for the game to load, false when it cannot be made. */
static bool CL_HandoverWriteSave(hostCopy_t *head, cstring_t path) {
    FILE *save = fopen(path, "wb");
    bool ok = save && CL_HandoverUnpack(head, save);
    if (save && fclose(save)) ok = false;
    if (!ok) fprintf(stderr, "CL_Handover: the copy of the game cannot be unpacked to %s\n", path);
    return ok;
}

/* Goes on with the game here. The old host is told nothing: one that leaves waits for this machine's server to call it,
 * and would pass it over if its client left. The disconnect notice of a load that fails offers to rejoin the old host. */
static void CL_HandoverTake(void) {
    hostCopy_t head;
    takeOver_t over = { .copy = &head, .host = cls.netchan.remote_address, .left = cl_hand.takes, .before_map = CL_PrepareSessionMap };
    hostCopyPlayer_t const *self;
    void *groups;
    PATHSTR path;
    bool ok;

    FS_UserPath("host-take.tmp", path, sizeof(path));
    if (!CL_HandoverWriteSave(&head, path) || !(self = CL_HandoverSelf(&head))) {
        remove(path);
        SAFE_DELETE(cl_hand.copy, MemFree);
        cl_hand.takes = false;
        CL_CopyTransferRefuse(); /* a host that leaves passes this machine over */
        return;
    }
    over.path = path, over.player = self->player;
    if (!over.left && (uint32_t)cl.frame.servertime > head.time) over.lost = (uint32_t)cl.frame.servertime - head.time;
    CL_RejoinOffer();
    groups = CL_HandoverGroups();
    cls.state = ca_connecting;
    CL_UseLoopback();
    cl_hand.groups = groups, cl_hand.hosts = over.player + 1;
    ok = SV_TakeOver(&over);
    remove(path);
    if (ok) Cvar_Set("cl_rejoin_game", "");
    else CL_HandoverNotice("The game could not go on at this machine.");
}

/* Two machines go on with a lost host's game when the calls of the one did not reach the other in time. Before anybody
 * came to either, the one with the lower player number keeps it: each would wait for the other, and both give up. */
static bool CL_HandoverYields(void) {
    return cl_hand.caller.ready && cl_hand.caller.player + 1 < cl_hand.hosts &&
           CL_RealTime() - cl_hand.caller.at < BZ_HOST_TURN_MSEC && SV_TakeOverAlone();
}

/* This machine's game is not its own to go on with: another machine has it, or none of the others came, for they play
 * on without this one (SV_TakeOverFrame). Whoever called is where they are; otherwise Rejoin asks the old host. */
static void CL_HandoverLeave(void) {
    clRejoin_t own;
    if (cl_hand.caller.ready) {
        CL_HandoverFollow();
        return;
    }
    CL_RejoinCurrent(&own);
    CL_HandoverNotice("None of the others came to this machine's game.");
    Cvar_Set("cl_rejoin_game", CL_RejoinFind(own.game, NULL) ? own.game : "");
}

/* Each client frame, outside of any message. */
void CL_HandoverFrame(void) {
    handoverMove_t const next = CL_HandoverNext();
    if (cl_hand.hosts && (SV_TakeOverFailed() || CL_HandoverYields())) CL_HandoverLeave();
    else if (next == HANDOVER_TAKE) CL_HandoverTake();
    else if (next == HANDOVER_FOLLOW) CL_HandoverFollow();
}
