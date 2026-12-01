/*
 * cl_mapxfer.c - LAN map transfer, joiner side (docs/architecture/network.md, "LAN map transfer").
 *
 * When the lobby names a map this client does not have, it asks the host for it with connectionless
 * "getmap" requests, collects the bursts in order, checks the CRC-32 and stores the file under the user's
 * Maps folder with the host's relative path, where the filesystem finds it. Then, or right away when the
 * map was already here, it confirms with the reliable "mapready <crc> <path>" the host waits for.
 */

#include "client.h"

#include <zlib.h>

static struct {
    bool active;
    PATHSTR path;          /* lobby map being received */
    uint8_t *data;
    uint32_t size, crc, received, requested_end, last_request, last_percent;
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
    cl_mapxfer.requested_end = cl_mapxfer.received + BZ_MAPXFER_BURST * BZ_MAPXFER_CHUNK;
    cl_mapxfer.last_request = SDL_GetTicks();
}

void CL_MapTransferReset(void) {
    free(cl_mapxfer.data);
    memset(&cl_mapxfer, 0, sizeof(cl_mapxfer));
    cl_mapxfer_confirmed[0] = '\0';
}

static void CL_MapXferConfirm(cstring_t path, uint32_t crc) {
    snprintf(cl_mapxfer_confirmed, sizeof(cl_mapxfer_confirmed), "%s", path);
    CL_MapXferCommand("mapready %08x \"%s\"", (unsigned)crc, path);
}

/* Called for every lobby setup: confirm the lobby map, or start fetching it from the host. */
void CL_MapTransferLobby(cstring_t map_path) {
    uint32_t size = 0;
    handle_t data;

    if (!map_path || !*map_path || cls.netchan.remote_address.type == NA_LOOPBACK) return;
    if (!strcasecmp(cl_mapxfer_confirmed, map_path)) return;
    if (cl_mapxfer.active && !strcasecmp(cl_mapxfer.path, map_path)) return;
    free(cl_mapxfer.data);
    memset(&cl_mapxfer, 0, sizeof(cl_mapxfer));
    data = FS_ReadFile(map_path, &size);
    if (data) {
        uint32_t crc = (uint32_t)crc32(0, data, (uInt)size);
        FS_FreeFile(data);
        CL_MapXferConfirm(map_path, crc);
        return;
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

/* Re-ask after a lost burst or a quiet host. */
void CL_MapTransferFrame(void) {
    if (!cl_mapxfer.active || cls.state < ca_connected) return;
    if (SDL_GetTicks() - cl_mapxfer.last_request >= 250) CL_MapXferRequest();
}

static void CL_MapXferFinish(void) {
    uint32_t crc = (uint32_t)crc32(0, cl_mapxfer.data, (uInt)cl_mapxfer.size);

    if (crc != cl_mapxfer.crc) {
        fprintf(stderr, "CL_MapTransfer: %s arrived damaged (crc %08x, host %08x); asking again\n",
                cl_mapxfer.path, (unsigned)crc, (unsigned)cl_mapxfer.crc);
        cl_mapxfer.received = 0;
        CL_MapXferRequest();
        return;
    }
    if (!FS_WriteUserMap(cl_mapxfer.path, cl_mapxfer.data, cl_mapxfer.size)) {
        fprintf(stderr, "CL_MapTransfer: cannot store %s\n", cl_mapxfer.path);
        CON_printf("The downloaded map could not be saved.");
        CL_MapTransferReset();
        return;
    }
    fprintf(stderr, "CL_MapTransfer: received %s (%u bytes, crc %08x)\n", cl_mapxfer.path,
            (unsigned)cl_mapxfer.size, (unsigned)crc);
    CON_printf("Map download complete.");
    CL_MapXferConfirm(cl_mapxfer.path, crc);
    free(cl_mapxfer.data);
    cl_mapxfer.data = NULL;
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
        fprintf(stderr, "CL_MapTransfer: the host cannot send %s\n", cl_mapxfer.path);
        CON_printf("The host cannot send this map.");
        CL_MapTransferReset();
        return true;
    }
    if (length > BZ_MAPXFER_CHUNK || msg->cursize < 4 + BZ_MAPXFER_HEADER + length) return true;
    if (!cl_mapxfer.data) {
        if (!(cl_mapxfer.data = malloc(size))) {
            CL_MapTransferReset();
            return true;
        }
        cl_mapxfer.size = size;
        cl_mapxfer.crc = crc;
    }
    if (size != cl_mapxfer.size || offset != cl_mapxfer.received || offset + length > size) return true;
    memcpy(cl_mapxfer.data + offset, in + 14, length);
    cl_mapxfer.received += length;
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
