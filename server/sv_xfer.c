/*
 * sv_xfer.c - bytes a client fetches in pieces with connectionless requests, paced for its transport
 * (docs/architecture/network.md, "LAN map transfer"): the map as it lies on disk, and what is packed first, a
 * multiplayer save or the replay (sv_savexfer.c) and a game's start data (sv_startdata.c).
 */

#include "server.h"

#include <stdlib.h>
#include <zlib.h>

static void SV_PutLong(uint8_t *out, uint32_t value) {
    out[0] = (uint8_t)value; out[1] = (uint8_t)(value >> 8); out[2] = (uint8_t)(value >> 16); out[3] = (uint8_t)(value >> 24);
}

/* Sends one window of a file as pieces under its tag, each paced for the joiner's transport (NET_MapXferPace): a LAN
 * burst of 1200-byte pieces, or over EOS P2P pieces that each fit one P2P packet. A zero size sends one empty piece,
 * which tells the joiner that this host cannot send the file. */
void SV_XferSend(netadr_t const *to, xferWindow_t const *win) {
    uint8_t packet[BZ_MAPXFER_HEADER + BZ_MAPXFER_CHUNK];
    uint32_t const chunk = NET_MapXferPace(to->type).chunk;
    uint32_t offset = win->offset;

    memcpy(packet, win->tag, BZ_MAPXFER_TAG_SIZE);
    if (!win->size) {
        memset(packet + BZ_MAPXFER_TAG_SIZE, 0, 14);
        Netchan_OutOfBand(NS_SERVER, *to, BZ_MAPXFER_HEADER, packet);
        return;
    }
    for (uint32_t at = 0; at < win->length; ) {
        uint32_t const length = MIN(chunk, win->length - at);
        SV_PutLong(packet + BZ_MAPXFER_TAG_SIZE, win->size);
        SV_PutLong(packet + BZ_MAPXFER_TAG_SIZE + 4, win->crc);
        SV_PutLong(packet + BZ_MAPXFER_TAG_SIZE + 8, offset);
        packet[BZ_MAPXFER_TAG_SIZE + 12] = (uint8_t)length;
        packet[BZ_MAPXFER_TAG_SIZE + 13] = (uint8_t)(length >> 8);
        memcpy(packet + BZ_MAPXFER_HEADER, win->bytes + at, length);
        Netchan_OutOfBand(NS_SERVER, *to, BZ_MAPXFER_HEADER + length, packet);
        offset += length, at += length;
    }
}

/* Packs `size` bytes for the clients that fetch them; false (logged) when it cannot. The fastest level: it packs a save
 * of 41 MB into 844 KB in 89 ms, and level 6 takes twice as long for a third less (#3030). */
bool SV_XferPack(xferPack_t *out, uint8_t const *raw, uint32_t size) {
    uLongf packed = compressBound(size);
    uint8_t *bytes = malloc(packed), *fit;
    int const err = bytes ? compress2(bytes, &packed, raw, size, Z_BEST_SPEED) : Z_MEM_ERROR;

    *out = (xferPack_t){ 0 };
    if (err != Z_OK) {
        fprintf(stderr, "SV_XferPack: cannot pack %u bytes (%d)\n", (unsigned)size, err);
        free(bytes);
        return false;
    }
    fit = realloc(bytes, packed); /* the bound is as large as the file itself, the packed bytes a fraction of it */
    *out = (xferPack_t){ fit ? fit : bytes, (uint32_t)packed, size, (uint32_t)crc32(crc32(0, NULL, 0), raw, size) };
    return true;
}

/* The end of an offer: how many bytes come, how many they unpack to and those bytes' CRC-32. */
void SV_XferOffer(sizeBuf_t *msg, xferPack_t const *pack) {
    MSG_WriteLong(msg, (int)pack->size);
    MSG_WriteLong(msg, (int)pack->raw);
    MSG_WriteLong(msg, (int)pack->crc);
}

/* Answers one request for packed bytes with the window at `offset`; an empty piece when there are none for it. */
void SV_XferAnswer(netadr_t const *to, cstring_t tag, xferPack_t const *pack, uint32_t offset) {
    uint32_t const at = MIN(offset, pack->size), want = MIN(NET_MapXferPace(to->type).window, pack->size - at);
    SV_XferSend(to, &(xferWindow_t){ tag, pack->size, pack->crc, at, want, pack->bytes ? pack->bytes + at : NULL });
}
