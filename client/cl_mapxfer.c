/*
 * cl_mapxfer.c - LAN and Internet map transfer, joiner side (docs/architecture/network.md, "LAN map transfer";
 * over EOS P2P docs/architecture/epic-online-services.md, "Maps"). Pacing follows the host's address type.
 *
 * When the lobby names a map this client does not have, it asks the host for it with connectionless
 * "getmap" requests, collects the bursts in order and writes each piece as it arrives to the map's .part file
 * under the user's Maps folder (the host's relative path), keeping a running CRC-32. With every byte in and the
 * CRC equal to the host's, the file is renamed into place, where the filesystem finds it. Then, or right away
 * when the map was already here, it confirms with the reliable "mapready <crc> <path>" the host waits for.
 */

#include "client.h"

#include <SDL2/SDL_timer.h>
#include <zlib.h>

static struct {
    bool active;
    PATHSTR path;          /* lobby map being received */
    FILE *part;            /* its .part file once the first piece came (FS_CreateUserMap) */
    uint32_t size, crc;    /* as the host states them */
    uint32_t sum;          /* CRC-32 of the bytes written so far */
    uint32_t received, requested_end, last_percent;
    uint32_t heard;        /* SDL ticks of the last request or new piece; a re-ask waits for silence since then */
} cl_mapxfer;
static PATHSTR cl_mapxfer_confirmed; /* lobby map already confirmed on this connection */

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
}

static void CL_MapXferRequest(void) {
    Netchan_OutOfBandPrint(NS_CLIENT, cls.netchan.remote_address, "getmap %d %u", BZ_PROTOCOL_VERSION,
                           (unsigned)cl_mapxfer.received);
    cl_mapxfer.requested_end = cl_mapxfer.received + NET_MapXferPace(cls.netchan.remote_address.type).window;
    cl_mapxfer.heard = SDL_GetTicks();
}

/* Drop a transfer and the .part file it wrote; the confirmed map stays confirmed. */
static void CL_MapXferStop(void) {
    if (cl_mapxfer.part) FS_CloseUserMap(cl_mapxfer.path, cl_mapxfer.part, false);
    memset(&cl_mapxfer, 0, sizeof(cl_mapxfer));
}

void CL_MapTransferReset(void) {
    CL_MapXferStop();
    cl_mapxfer_confirmed[0] = '\0';
}

static void CL_MapXferConfirm(cstring_t path, uint32_t crc) {
    snprintf(cl_mapxfer_confirmed, sizeof(cl_mapxfer_confirmed), "%s", path);
    CL_MapXferCommand("mapready %08x \"%s\"", (unsigned)crc, path);
}

/* Called for every lobby setup: confirm the lobby map, or start fetching it from the host. */
void CL_MapTransferLobby(cstring_t map_path) {
    fsStream_t local;
    uint32_t crc;

    if (!map_path || !*map_path || cls.netchan.remote_address.type == NA_LOOPBACK) return;
    if (!strcasecmp(cl_mapxfer_confirmed, map_path)) return;
    if (cl_mapxfer.active && !strcasecmp(cl_mapxfer.path, map_path)) return;
    CL_MapXferStop();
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

/* Re-ask after a lost piece or a quiet host: once no new piece came for the transport's retry time. It counted from
 * the request alone, which over a slow EOS relay would ask for a window again while the last one was still coming. */
void CL_MapTransferFrame(void) {
    if (!cl_mapxfer.active || cls.state < ca_connected) return;
    if (SDL_GetTicks() - cl_mapxfer.heard >= NET_MapXferPace(cls.netchan.remote_address.type).retry) CL_MapXferRequest();
}

static void CL_MapXferFinish(void) {
    FILE *part = cl_mapxfer.part;

    cl_mapxfer.part = NULL;
    if (cl_mapxfer.sum != cl_mapxfer.crc) {
        fprintf(stderr, "CL_MapTransfer: %s arrived damaged (crc %08x, host %08x); asking again\n",
                cl_mapxfer.path, (unsigned)cl_mapxfer.sum, (unsigned)cl_mapxfer.crc);
        FS_CloseUserMap(cl_mapxfer.path, part, false);
        cl_mapxfer.received = 0;
        CL_MapXferRequest();
        return;
    }
    if (!FS_CloseUserMap(cl_mapxfer.path, part, true)) {
        fprintf(stderr, "CL_MapTransfer: cannot store %s\n", cl_mapxfer.path);
        CON_printf("The downloaded map could not be saved.");
        CL_MapTransferReset();
        return;
    }
    fprintf(stderr, "CL_MapTransfer: received %s (%u bytes, crc %08x)\n", cl_mapxfer.path,
            (unsigned)cl_mapxfer.size, (unsigned)cl_mapxfer.sum);
    CON_printf("Map download complete.");
    CL_MapXferConfirm(cl_mapxfer.path, cl_mapxfer.sum);
    cl_mapxfer.active = false;
    CL_RejoinMapReady(); /* a rejoin waits for the map before it asks for the game */
}

/* Handles a "mapdata" packet; returns false for every other connectionless packet. */
bool CL_MapTransferPacket(netadr_t const *from, sizeBuf_t *msg) {
    uint8_t const *in;
    uint32_t size, crc, offset, length, percent;

    if (msg->cursize < 4 + BZ_MAPXFER_HEADER || memcmp(msg->data + 4, BZ_MAPXFER_TAG, BZ_MAPXFER_TAG_SIZE)) return false;
    if (!cl_mapxfer.active || !NET_CompareAdr(from, &cls.netchan.remote_address)) return true;
    in = msg->data + 4 + BZ_MAPXFER_TAG_SIZE;
    size = CL_MapXferLong(in);
    crc = CL_MapXferLong(in + 4);
    offset = CL_MapXferLong(in + 8);
    length = (uint32_t)in[12] | ((uint32_t)in[13] << 8);
    if (!size || size > BZ_MAPXFER_MAX_SIZE) {
        if (size) fprintf(stderr, "CL_MapTransfer: the host states %u bytes for %s, more than any map (%u); refused\n",
                          (unsigned)size, cl_mapxfer.path, (unsigned)BZ_MAPXFER_MAX_SIZE);
        else fprintf(stderr, "CL_MapTransfer: the host cannot send %s\n", cl_mapxfer.path);
        CON_printf("The host cannot send this map.");
        CL_MapTransferReset();
        return true;
    }
    if (length > BZ_MAPXFER_CHUNK || msg->cursize < 4 + BZ_MAPXFER_HEADER + length) return true;
    if (!cl_mapxfer.part) {
        if (!(cl_mapxfer.part = FS_CreateUserMap(cl_mapxfer.path))) {
            fprintf(stderr, "CL_MapTransfer: cannot write %s\n", cl_mapxfer.path);
            CON_printf("The downloaded map could not be saved.");
            CL_MapTransferReset();
            return true;
        }
        cl_mapxfer.size = size;
        cl_mapxfer.crc = crc;
        cl_mapxfer.sum = (uint32_t)crc32(0, NULL, 0);
    }
    /* a piece of another size belongs to an older transfer; only the next piece in order is taken */
    if (size != cl_mapxfer.size || offset != cl_mapxfer.received || offset + length > size) return true;
    if (fwrite(in + 14, 1, length, cl_mapxfer.part) != length) {
        fprintf(stderr, "CL_MapTransfer: cannot write %s at %u\n", cl_mapxfer.path, (unsigned)offset);
        CON_printf("The downloaded map could not be saved.");
        CL_MapTransferReset();
        return true;
    }
    cl_mapxfer.sum = (uint32_t)crc32(cl_mapxfer.sum, in + 14, length);
    cl_mapxfer.received += length;
    cl_mapxfer.heard = SDL_GetTicks();
    percent = (uint32_t)((uint64_t)cl_mapxfer.received * 100 / size);
    if (percent / 10 != cl_mapxfer.last_percent / 10) {
        cl_mapxfer.last_percent = percent;
        fprintf(stderr, "CL_MapTransfer: %u%%\n", (unsigned)percent);
        CL_MapXferCommand("mapprogress %u", (unsigned)percent);
    }
    if (cl_mapxfer.received == size) CL_MapXferFinish();
    else if (cl_mapxfer.received >= cl_mapxfer.requested_end) CL_MapXferRequest();
    return true;
}
