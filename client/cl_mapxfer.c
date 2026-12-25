/*
 * cl_mapxfer.c - files from the host, joiner side: the lobby map (docs/architecture/network.md, "LAN map transfer";
 * over EOS P2P docs/architecture/epic-online-services.md, "Maps"), a multiplayer save or the game's replay the host
 * offers (svc_save_offer, "Save transfer") and the game's start data (svc_start_data, docs/architecture/start-data.md).
 * Pacing follows the host's address type.
 *
 * When the lobby names a map this client does not have, it asks the host for it with connectionless
 * "getmap" requests, collects the bursts in order and writes each piece as it arrives to the map's .part file
 * under the user's Maps folder (the host's relative path), keeping a running CRC-32. With every byte in and the
 * CRC equal to the host's, the file is renamed into place, where the filesystem finds it. Then, or right away
 * when the map was already here, it confirms with the reliable "mapready <crc> <path>" the host waits for.
 *
 * An offered save comes the same way, asked with "getsave", into its .part file in the multiplayer saves' folder (a
 * replay in the replays folder); once whole and matching it is renamed into place, and the reliable
 * "saveready <crc>" lets the host forget it. It comes packed (server/sv_xfer.c), and so does the start data, asked with
 * "getstart", which is unpacked in memory and read at once (cl_startdata.c). A copy of the game for the machine that
 * goes on with it (cl_handover.c) is offered as a save is and stays in memory as it comes, packed.
 */

#include "client.h"
#include "cl_replay.h"
#include "../common/game_storage.h"

#include <SDL2/SDL_timer.h>
#include <zlib.h>

#define XFER_UNPACK_BYTES (64 * 1024) // bytes unpacked at a time; a piece of 1200 bytes of a save holds about 59 KB
#define XFER_COPY_MAX (64u * 1024 * 1024) // bytes of a copy of the game that this machine keeps in memory; those of the
                                          // maps measured have 0.8 to 3 MB, packed from 23 to 58

/* One file coming from the host in pieces. */
typedef struct {
    bool active;
    bool replay; /* only the fixed LastReplay destination can enable a local replay chooser */
    bool offered;          /* an offer stated size, raw and crc; otherwise the first piece does */
    bool packed;           /* what comes is unpacked on the way */
    bool begun;            /* its first piece came */
    PATHSTR path;          /* the lobby map's relative path, or the save's disk path */
    FILE *part;            /* its .part file once the first piece came */
    uint8_t *block;        /* the start data's bytes or a game's copy, in memory instead */
    uint32_t size;         /* the bytes that come, as the host states them */
    uint32_t raw, crc;     /* the file's own size and CRC-32, as the host states them */
    uint32_t unpacks;      /* what a copy that stays packed unpacks to */
    uint32_t stored, sum;  /* the file's bytes written so far and their CRC-32 */
    uint32_t received, requested_end, last_percent;
    bool fresh;            /* a request or a new piece since the last frame */
    uint32_t heard;        /* CL_RealTime() of the frame after the last of them; a re-ask waits for silence since then */
    uint32_t started;      /* SDL ticks of the offer, for the log */
    z_stream unpack;       /* zlib's state from piece to piece of a packed file */
} clXfer_t;

/* How one kind of file is asked for and stored. */
typedef struct {
    cstring_t verb;                                   /* the request: "getmap", "getsave" or "getstart" */
    FILE *(*create)(cstring_t path);                  /* opens the .part file for path; NULL: it stays in memory */
    bool (*close)(cstring_t path, FILE *part, bool keep);
} clXferKind_t;

/* What one piece did to a transfer. */
typedef enum {
    XFER_PIECE_SKIPPED,    /* malformed, of an older transfer or out of order: nothing changed */
    XFER_PIECE_TAKEN,      /* written; more to come */
    XFER_PIECE_REFUSED,    /* the host stated no size (it cannot send the file) or one no file has */
    XFER_PIECE_OVERSIZED,  /* it unpacks to more than the host announced */
    XFER_PIECE_UNWRITABLE, /* the .part file could not be made or written */
    XFER_PIECE_DAMAGED,    /* the last piece came and the CRC differs, or it does not unpack: asked from the start */
    XFER_PIECE_UNSTORED,   /* the last piece came and the file could not be put in place */
    XFER_PIECE_DONE,       /* the file is in place */
} xferPiece_t;

static clXferKind_t const cl_map_kind = { "getmap", FS_CreateUserMap, FS_CloseUserMap };
static clXferKind_t const cl_save_kind = { "getsave", FS_CreatePartFile, FS_ClosePartFile };
static clXferKind_t const cl_start_kind = { "getstart" };
static clXferKind_t const cl_copy_kind = { "getsave" }; /* the host serves one offered file at a time, a save or a copy */
static clXfer_t cl_mapxfer, cl_savexfer, cl_startxfer, cl_copyxfer;
static bool cl_received_replay;
static PATHSTR cl_mapxfer_confirmed; /* lobby map already confirmed in this netchan session (CL_MapTransferSession) */

static uint32_t CL_MapXferLong(uint8_t const *in) {
    return (uint32_t)in[0] | ((uint32_t)in[1] << 8) | ((uint32_t)in[2] << 16) | ((uint32_t)in[3] << 24);
}

static void CL_MapXferCommand(cstring_t format, ...) {
    char text[MAX_PATHLEN + 64];
    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    MSG_WriteByte(&cls.netchan.message, clc_stringcmd);
    MSG_WriteString(&cls.netchan.message, text);
    Netchan_MessageToReliable(&cls.netchan); /* a lost "mapready" kept the host from starting the game (#2997) */
}

static void CL_XferRequest(clXfer_t *x, clXferKind_t const *kind) {
    Netchan_OutOfBandPrint(NS_CLIENT, cls.netchan.remote_address, "%s %d %u", kind->verb, BZ_PROTOCOL_VERSION,
                           (unsigned)x->received);
    x->requested_end = x->received + NET_MapXferPace(cls.netchan.remote_address.type).window;
    x->fresh = true;
}

/* Forget what came of a file, and the .part file it went to. */
static void CL_XferRewind(clXfer_t *x, clXferKind_t const *kind) {
    if (x->part) kind->close(x->path, x->part, false), x->part = NULL;
    if (x->begun && x->packed) inflateEnd(&x->unpack);
    x->begun = false, x->received = 0;
}

/* Drop a transfer and what it wrote. */
static void CL_XferStop(clXfer_t *x, clXferKind_t const *kind) {
    CL_XferRewind(x, kind);
    SAFE_DELETE(x->block, MemFree);
    memset(x, 0, sizeof(*x));
}

/* What came does not make the host's file: ask for it from its start. */
static xferPiece_t CL_XferAgain(clXfer_t *x, clXferKind_t const *kind) {
    CL_XferRewind(x, kind);
    CL_XferRequest(x, kind);
    return XFER_PIECE_DAMAGED;
}

/* Re-ask after a lost piece or a quiet host: once no new piece came for the transport's retry time. It counted from
 * the request alone, which over a slow EOS relay would ask for a window again while the last one was still coming. The
 * frame a request goes out in is no silence: the one that loads the art of the loading screen takes half a second. */
static void CL_XferFrame(clXfer_t *x, clXferKind_t const *kind) {
    if (!x->active) return;
    if (x->fresh) x->heard = CL_RealTime(), x->fresh = false;
    else if (CL_RealTime() - x->heard >= NET_MapXferPace(cls.netchan.remote_address.type).retry) CL_XferRequest(x, kind);
}

/* The first piece came: open what the file goes to. */
static bool CL_XferBegin(clXfer_t *x, clXferKind_t const *kind) {
    if (kind->create) x->part = kind->create(x->path);
    else if (!x->block) x->block = MemAlloc((long)x->raw);
    if (!x->part && !x->block) return false;
    x->stored = 0, x->sum = (uint32_t)crc32(0, NULL, 0);
    memset(&x->unpack, 0, sizeof(x->unpack));
    return x->begun = !x->packed || inflateInit(&x->unpack) == Z_OK;
}

/* The file's next bytes. A few packed ones can make gigabytes, so no more than the host announced are kept. */
static xferPiece_t CL_XferStore(clXfer_t *x, uint8_t const *bytes, uint32_t length) {
    if (length > x->raw - x->stored) return XFER_PIECE_OVERSIZED;
    if (x->part && fwrite(bytes, 1, length, x->part) != length) return XFER_PIECE_UNWRITABLE;
    if (x->block) memcpy(x->block + x->stored, bytes, length);
    x->sum = (uint32_t)crc32(x->sum, bytes, length);
    x->stored += length;
    return XFER_PIECE_TAKEN;
}

/* One piece of a packed file: zlib goes on where the last piece ended, so a save of 50 MB is never whole in memory. */
static xferPiece_t CL_XferUnpack(clXfer_t *x, uint8_t const *bytes, uint32_t length) {
    static uint8_t out[XFER_UNPACK_BYTES]; /* the main thread's alone */
    xferPiece_t got = XFER_PIECE_TAKEN;
    int err = Z_OK;

    x->unpack.next_in = (Bytef *)bytes, x->unpack.avail_in = length;
    do {
        x->unpack.next_out = out, x->unpack.avail_out = sizeof(out);
        err = inflate(&x->unpack, Z_NO_FLUSH);
        if (err == Z_BUF_ERROR) break; /* all of the piece is used and all it makes is stored */
        if (err != Z_OK && err != Z_STREAM_END) return XFER_PIECE_DAMAGED;
        got = CL_XferStore(x, out, sizeof(out) - x->unpack.avail_out);
    } while (got == XFER_PIECE_TAKEN && err == Z_OK && !x->unpack.avail_out);
    return got;
}

/* Takes one piece of the tagged packet msg for transfer x: only the next piece in order is written, and after the
 * last the file is checked against the host's CRC and put in place. */
static xferPiece_t CL_XferPiece(clXfer_t *x, clXferKind_t const *kind, sizeBuf_t const *msg) {
    uint8_t const *in = msg->data + 4 + BZ_MAPXFER_TAG_SIZE;
    uint32_t const size = CL_MapXferLong(in), crc = CL_MapXferLong(in + 4), offset = CL_MapXferLong(in + 8);
    uint32_t const length = (uint32_t)in[12] | ((uint32_t)in[13] << 8);
    xferPiece_t got;
    FILE *part;

    if (!size || size > BZ_MAPXFER_MAX_SIZE) {
        if (!x->offered) x->size = size;
        return XFER_PIECE_REFUSED;
    }
    if (length > BZ_MAPXFER_CHUNK || msg->cursize < 4 + BZ_MAPXFER_HEADER + length) return XFER_PIECE_SKIPPED;
    if (!x->offered && !x->begun) x->size = x->raw = size, x->crc = crc; /* no offer: the first piece tells */
    /* a piece of another file belongs to an older transfer; only the next piece in order is taken */
    if (size != x->size || crc != x->crc || offset != x->received || offset + length > size) return XFER_PIECE_SKIPPED;
    if (!x->begun && !CL_XferBegin(x, kind)) return XFER_PIECE_UNWRITABLE;
    got = x->packed ? CL_XferUnpack(x, in + 14, length) : CL_XferStore(x, in + 14, length);
    if (got == XFER_PIECE_DAMAGED) return CL_XferAgain(x, kind);
    if (got != XFER_PIECE_TAKEN) return got;
    x->received += length;
    x->fresh = true;
    if (x->received < size) {
        if (x->received >= x->requested_end) CL_XferRequest(x, kind);
        return XFER_PIECE_TAKEN;
    }
    if (x->stored != x->raw || x->sum != x->crc) return CL_XferAgain(x, kind);
    part = x->part, x->part = NULL;
    return !part || kind->close(x->path, part, true) ? XFER_PIECE_DONE : XFER_PIECE_UNSTORED;
}

/* The map's transfer */

static void CL_MapXferRequest(void) { CL_XferRequest(&cl_mapxfer, &cl_map_kind); }

/* Drop the map's transfer and forget the confirmed map; a save coming in goes on. */
static void CL_MapXferReset(void) {
    CL_XferStop(&cl_mapxfer, &cl_map_kind);
    cl_mapxfer_confirmed[0] = '\0';
}

bool CL_ReceivedReplay(void) { return cl_received_replay; }

/* A new connection or none: no file is coming any more. */
void CL_MapTransferReset(void) {
    cl_received_replay = false;
    CL_MapXferReset();
    CL_XferStop(&cl_savexfer, &cl_save_kind);
    CL_XferStop(&cl_copyxfer, &cl_copy_kind);
    CL_XferStop(&cl_startxfer, &cl_start_kind);
    CL_StartDataExpect(false);
}

/* A new netchan session (CL_ClearState) dropped what the old one still had to send, a "mapready" included, so the next
 * lobby setup confirms the map again. The confirmation used to count for the whole connection: an Internet guest whose
 * slow relay made it repeat its connect got a second client_connect after the lobby setup, lost its "mapready", and
 * the host waited for its map for good. A file coming in goes on: its requests are out of band. Start data does not: it
 * is the game's that was left, and the new session's "new" is answered with its own. */
void CL_MapTransferSession(void) {
    cl_mapxfer_confirmed[0] = '\0';
    CL_XferStop(&cl_startxfer, &cl_start_kind);
    CL_StartDataExpect(false);
}

static void CL_MapXferConfirm(cstring_t path, uint32_t crc) {
    /* a path is a PATHSTR; GCC sizes the receiver's (a struct member) by the struct and warned of truncation */
    if (snprintf(cl_mapxfer_confirmed, sizeof(cl_mapxfer_confirmed), "%s", path) >= (int)sizeof(cl_mapxfer_confirmed))
        fprintf(stderr, "CL_MapTransfer: the map path %s is too long to remember\n", path);
    CL_MapXferCommand("mapready %08x \"%s\"", (unsigned)crc, path);
}

/* Called for every lobby setup: confirm the lobby map, or start fetching it from the host. */
void CL_MapTransferLobby(cstring_t map_path) {
    fsStream_t local;
    uint32_t crc;

    if (!map_path || !*map_path || cls.netchan.remote_address.type == NA_LOOPBACK) return;
    if (!strcasecmp(cl_mapxfer_confirmed, map_path)) return;
    if (cl_mapxfer.active && !strcasecmp(cl_mapxfer.path, map_path)) return;
    CL_XferStop(&cl_mapxfer, &cl_map_kind);
    if (FS_OpenStream(map_path, &local)) {
        bool const read = FS_CrcStream(&local, &crc);
        FS_CloseStream(&local);
        if (read) {
            CL_MapXferConfirm(map_path, crc);
            return;
        }
        fprintf(stderr, "CL_MapTransfer: cannot read %s; downloading it from the host\n", map_path);
    }
    if (!FS_UserMapPathValid(map_path)) {
        fprintf(stderr, "CL_MapTransfer: refusing to download a map with an unsafe path: %s\n", map_path);
        return;
    }
    fprintf(stderr, "CL_MapTransfer: downloading %s from the host\n", map_path);
    CON_printf("Downloading the map from the host...");
    cl_mapxfer.active = true;
    snprintf(cl_mapxfer.path, sizeof(cl_mapxfer.path), "%s", map_path);
    CL_MapXferRequest();
}

void CL_MapTransferFrame(void) {
    if (cls.state < ca_connected) return;
    CL_XferFrame(&cl_mapxfer, &cl_map_kind);
    CL_XferFrame(&cl_savexfer, &cl_save_kind);
    CL_XferFrame(&cl_copyxfer, &cl_copy_kind);
    CL_XferFrame(&cl_startxfer, &cl_start_kind);
}

/* The end of an offer (SV_XferOffer): how many bytes come, how many they unpack to and those bytes' CRC-32. False for a
 * size no transfer has; `most` bounds what it may unpack to. */
static bool CL_XferReadOffer(clXfer_t *x, sizeBuf_t *msg, uint32_t most) {
    x->size = (uint32_t)MSG_ReadLong(msg);
    x->raw = (uint32_t)MSG_ReadLong(msg);
    x->crc = (uint32_t)MSG_ReadLong(msg);
    x->offered = x->packed = true;
    return x->size && x->size <= BZ_MAPXFER_MAX_SIZE && x->raw && x->raw <= most;
}

/* Tells the host that this machine will not go on with the game: it may be waiting for that to leave. */
void CL_CopyTransferRefuse(void) { CL_MapXferCommand("saveready 0"); }

/* The host offers a copy of the game that this machine can go on from (cl_handover.c). It stays packed, so what is
 * stored is what comes, and the offer's CRC-32 is that of the packed bytes. */
static void CL_CopyTransferOffer(clXfer_t const *offer, bool sized) {
    CL_XferStop(&cl_savexfer, &cl_save_kind);
    CL_XferStop(&cl_copyxfer, &cl_copy_kind);
    if (!CL_HandoverWants() || !sized || offer->size > XFER_COPY_MAX) {
        fprintf(stderr, "CL_CopyTransfer: refusing a copy of the game (%u bytes)\n", (unsigned)offer->size);
        CL_CopyTransferRefuse();
        return;
    }
    cl_copyxfer = *offer;
    cl_copyxfer.packed = false, cl_copyxfer.unpacks = offer->raw, cl_copyxfer.raw = offer->size;
    cl_copyxfer.active = true;
    CL_XferRequest(&cl_copyxfer, &cl_copy_kind);
}

/* A piece of that copy; a whole one is cl_handover.c's, which says whether this machine can go on from it. */
static void CL_CopyTransferPiece(sizeBuf_t const *msg) {
    clXfer_t *x = &cl_copyxfer;
    xferPiece_t const got = CL_XferPiece(x, &cl_copy_kind, msg);
    if (got == XFER_PIECE_DAMAGED)
        fprintf(stderr, "CL_CopyTransfer: the copy of the game arrived damaged (crc %08x, host %08x); asking again\n",
                (unsigned)x->sum, (unsigned)x->crc);
    if (got == XFER_PIECE_SKIPPED || got == XFER_PIECE_TAKEN || got == XFER_PIECE_DAMAGED) return;
    uint8_t *const block = x->block;
    if (got != XFER_PIECE_DONE) fprintf(stderr, "CL_CopyTransfer: the copy of the game cannot be fetched\n");
    else x->block = NULL;
    if (got == XFER_PIECE_DONE && CL_HandoverCopy(block, x->size, x->unpacks)) CL_MapXferCommand("saveready %08x", (unsigned)x->sum);
    else CL_CopyTransferRefuse();
    CL_XferStop(x, &cl_copy_kind);
}

/* A save piece ("savedata"): the offered save comes in; nothing shows, as 1.29.2's guest showed nothing. */
static void CL_SaveTransferPiece(sizeBuf_t const *msg) {
    clXfer_t *x = &cl_savexfer;
    switch (CL_XferPiece(x, &cl_save_kind, msg)) {
    case XFER_PIECE_REFUSED:
        fprintf(stderr, "CL_SaveTransfer: the host cannot send %s\n", x->path);
        CL_XferStop(x, &cl_save_kind);
        break;
    case XFER_PIECE_OVERSIZED:
        fprintf(stderr, "CL_SaveTransfer: %s unpacks to more than the %u bytes the host announced; refused\n", x->path,
                (unsigned)x->raw);
        CL_XferStop(x, &cl_save_kind);
        break;
    case XFER_PIECE_UNWRITABLE:
    case XFER_PIECE_UNSTORED:
        fprintf(stderr, "CL_SaveTransfer: cannot write %s\n", x->path);
        CL_XferStop(x, &cl_save_kind);
        break;
    case XFER_PIECE_DAMAGED:
        fprintf(stderr, "CL_SaveTransfer: %s arrived damaged (crc %08x, host %08x); asking again\n", x->path,
                (unsigned)x->sum, (unsigned)x->crc);
        break;
    case XFER_PIECE_DONE:
        fprintf(stderr, "CL_SaveTransfer: received %s (%u bytes, %u packed, crc %08x)\n", x->path, (unsigned)x->raw,
                (unsigned)x->size, (unsigned)x->sum);
        CL_MapXferCommand("saveready %08x", (unsigned)x->sum);
        if (x->replay) cl_received_replay = true;
        CL_XferStop(x, &cl_save_kind);
        break;
    default:
        break;
    }
}

/* svc_save_offer [byte gameStorageKind_t] [string name] [the offer's sizes and CRC-32]: the host offers this machine a
 * multiplayer save (the host's, or this player's own) or the replay it recorded; fetch is false where the message is
 * only read (a replay being watched). */
void CL_ParseSaveOffer(sizeBuf_t *msg, bool fetch) {
    uint32_t const kind = (uint32_t)MSG_ReadByte(msg);
    clXfer_t offer = { 0 };
    PATHSTR name;

    MSG_ReadStringN(msg, name, sizeof(name));
    bool const sized = CL_XferReadOffer(&offer, msg, BZ_MAPXFER_MAX_SIZE);
    if (!fetch || cls.netchan.remote_address.type == NA_LOOPBACK) return;
    if (kind == GAME_STORAGE_HOST_COPY) {
        CL_CopyTransferOffer(&offer, sized);
        return;
    }
    /* A host can supply this recording, never the name of a guest's personal replay to replace. */
    if ((kind != GAME_STORAGE_MULTIPLAYER_SAVE && kind != GAME_STORAGE_REPLAY) || !sized ||
        (kind == GAME_STORAGE_REPLAY && strcmp(name, "LastReplay")) || !name[0] || !strcmp(name, ".") || !strcmp(name, "..") ||
        strpbrk(name, "/\\:")) {
        fprintf(stderr, "CL_SaveTransfer: refusing the offered file %s (kind %u, %u bytes)\n", name, (unsigned)kind,
                (unsigned)offer.raw);
        return;
    }
    if (cl_savexfer.active) fprintf(stderr, "CL_SaveTransfer: %s replaces %s before it arrived\n", name, cl_savexfer.path);
    CL_XferStop(&cl_savexfer, &cl_save_kind);
    CL_XferStop(&cl_copyxfer, &cl_copy_kind); /* the host forgot that offer for this one */
    cl_savexfer = offer;
    /* the host's replay replaces this machine's LastReplay, as 1.29.2's guest wrote its own (#948) */
    if (kind == GAME_STORAGE_REPLAY) {
        cl_received_replay = false;
        cl_savexfer.replay = true;
        FS_ReplayPath(name, true, cl_savexfer.path, sizeof(cl_savexfer.path));
    }
    else FS_MultiplayerSavePath(name, cl_savexfer.path, sizeof(cl_savexfer.path));
    if (!cl_savexfer.path[0]) {
        fprintf(stderr, "CL_SaveTransfer: no folder to keep %s in\n", name);
        return;
    }
    fprintf(stderr, "CL_SaveTransfer: receiving %s from the host\n", cl_savexfer.path);
    cl_savexfer.active = true;
    CL_XferRequest(&cl_savexfer, &cl_save_kind);
}

/* A piece of the start data ("gamedata"). One the host cannot send belongs to a game that is over, whose guests hear of
 * the next one, so this only goes on asking. */
static void CL_StartDataPiece(sizeBuf_t const *msg) {
    clXfer_t *x = &cl_startxfer;
    xferPiece_t const got = CL_XferPiece(x, &cl_start_kind, msg);
    if (got == XFER_PIECE_DAMAGED)
        fprintf(stderr, "CL_StartData: it arrived damaged (crc %08x, host %08x); asking again\n", (unsigned)x->sum,
                (unsigned)x->crc);
    if (got == XFER_PIECE_OVERSIZED || got == XFER_PIECE_UNWRITABLE)
        Com_Error(ERR_DROP, "The host's start data cannot be unpacked to the %u bytes it announced", (unsigned)x->raw);
    if (got != XFER_PIECE_DONE) return;
    fprintf(stderr, "CL_StartData: received %u bytes (%u packed) in %u ms\n", (unsigned)x->raw, (unsigned)x->size,
            (unsigned)(SDL_GetTicks() - x->started));
    uint8_t *const block = x->block;
    uint32_t const size = x->raw;
    x->block = NULL; /* it outlives the transfer, which ends before a message of the block can end it */
    CL_XferStop(x, &cl_start_kind);
    CL_ReadStartData(block, size);
    MemFree(block);
}

/* svc_start_data [the offer's sizes and CRC-32]: the configstrings and baselines of the game this machine joins, to
 * fetch as one block; fetch is false where the message is only read (a replay being watched). */
void CL_ParseStartData(sizeBuf_t *msg, bool fetch) {
    clXfer_t offer = { 0 };
    bool const sized = CL_XferReadOffer(&offer, msg, BZ_STARTXFER_MAX);
    if (!fetch || cls.netchan.remote_address.type == NA_LOOPBACK) return;
    if (!sized) Com_Error(ERR_DROP, "The host offers %u bytes of start data", (unsigned)offer.raw);
    CL_XferStop(&cl_startxfer, &cl_start_kind);
    offer.active = true, offer.started = SDL_GetTicks();
    cl_startxfer = offer;
    CL_StartDataExpect(true);
    CL_XferRequest(&cl_startxfer, &cl_start_kind);
}

/* svc_save_offer, svc_start_data and svc_host_transfer: what a host offers or tells its guests about the session. A
 * replay recorded them, but has no host to fetch from or to lose. */
void CL_ParseHostNews(uint32_t op, sizeBuf_t *msg) {
    bool const live = !CL_ReplayActive();
    if (op == svc_save_offer) CL_ParseSaveOffer(msg, live);
    else if (op == svc_start_data) CL_ParseStartData(msg, live);
    else CL_ParseHostTransfer(msg, live);
}

/* Handles a "mapdata", "savedata" or "gamedata" packet; returns false for every other connectionless packet. */
bool CL_MapTransferPacket(netadr_t const *from, sizeBuf_t *msg) {
    clXfer_t *x = &cl_mapxfer;
    xferPiece_t got;
    uint32_t percent;

    if (msg->cursize < 4 + BZ_MAPXFER_HEADER) return false;
    if (!memcmp(msg->data + 4, BZ_SAVEXFER_TAG, BZ_MAPXFER_TAG_SIZE)) {
        if (!NET_CompareAdr(from, &cls.netchan.remote_address)) return true;
        if (cl_copyxfer.active) CL_CopyTransferPiece(msg);
        else if (cl_savexfer.active) CL_SaveTransferPiece(msg);
        return true;
    }
    if (!memcmp(msg->data + 4, BZ_STARTXFER_TAG, BZ_MAPXFER_TAG_SIZE)) {
        if (cl_startxfer.active && NET_CompareAdr(from, &cls.netchan.remote_address)) CL_StartDataPiece(msg);
        return true;
    }
    if (memcmp(msg->data + 4, BZ_MAPXFER_TAG, BZ_MAPXFER_TAG_SIZE)) return false;
    if (!x->active || !NET_CompareAdr(from, &cls.netchan.remote_address)) return true;
    got = CL_XferPiece(x, &cl_map_kind, msg);
    /* the lobby hears the progress in steps, the last one before "mapready" */
    percent = (uint32_t)((uint64_t)x->received * 100 / MAX(x->size, 1u));
    if ((got == XFER_PIECE_TAKEN || got == XFER_PIECE_DONE) && percent / 10 != x->last_percent / 10) {
        x->last_percent = percent;
        fprintf(stderr, "CL_MapTransfer: %u%%\n", (unsigned)percent);
        CL_MapXferCommand("mapprogress %u", (unsigned)percent);
    }
    switch (got) {
    case XFER_PIECE_REFUSED:
        if (x->size) fprintf(stderr, "CL_MapTransfer: the host states %u bytes for %s, more than any map (%u); refused\n",
                             (unsigned)x->size, x->path, (unsigned)BZ_MAPXFER_MAX_SIZE);
        else fprintf(stderr, "CL_MapTransfer: the host cannot send %s\n", x->path);
        CON_printf("The host cannot send this map.");
        CL_MapXferReset();
        return true;
    case XFER_PIECE_UNWRITABLE:
        fprintf(stderr, "CL_MapTransfer: cannot write %s at %u\n", x->path, (unsigned)x->received);
        CON_printf("The downloaded map could not be saved.");
        CL_MapXferReset();
        return true;
    case XFER_PIECE_DAMAGED:
        fprintf(stderr, "CL_MapTransfer: %s arrived damaged (crc %08x, host %08x); asking again\n", x->path,
                (unsigned)x->sum, (unsigned)x->crc);
        return true;
    case XFER_PIECE_UNSTORED:
        fprintf(stderr, "CL_MapTransfer: cannot store %s\n", x->path);
        CON_printf("The downloaded map could not be saved.");
        CL_MapXferReset();
        return true;
    case XFER_PIECE_DONE:
        fprintf(stderr, "CL_MapTransfer: received %s (%u bytes, crc %08x)\n", x->path, (unsigned)x->size,
                (unsigned)x->sum);
        CON_printf("Map download complete.");
        CL_MapXferConfirm(x->path, x->sum);
        x->active = false;
        CL_RejoinMapReady(); /* a rejoin waits for the map before it asks for the game */
        return true;
    default:
        return true;
    }
}
