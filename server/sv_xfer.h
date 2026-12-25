/* sv_xfer.h — what a client fetches from the host in pieces (docs/architecture/network.md): the map (server/sv_lan.c),
 * a multiplayer save or the replay (server/sv_savexfer.c) and a game's start data (server/sv_startdata.c). Included by
 * server.h after client_t. */
#ifndef sv_xfer_h
#define sv_xfer_h

#include "server.h" /* client_t, for a file that includes this one first */

/* One window of a file sent in the map transfer's pieces (sv_lan.c): the tag, the whole file's size and CRC-32, the
 * window's offset and length, and its bytes. */
typedef struct { cstring_t tag; uint32_t size, crc, offset, length; uint8_t const *bytes; } xferWindow_t;
void SV_XferSend(netadr_t const *to, xferWindow_t const *win);

/* Bytes packed once with zlib and sent in such windows: the packed ones (malloc'd) and their number, then the size and
 * the CRC-32 of what they unpack to. The offer states all three, and the client keeps nothing that differs. */
typedef struct { uint8_t *bytes; uint32_t size, raw, crc; } xferPack_t;
bool SV_XferPack(xferPack_t *out, uint8_t const *raw, uint32_t size);
void SV_XferOffer(sizeBuf_t *msg, xferPack_t const *pack);
void SV_XferAnswer(netadr_t const *to, cstring_t tag, xferPack_t const *pack, uint32_t offset);

// sv_lan.c
void SV_MapTransferRequest(netadr_t const *from, uint32_t offset);
void SV_MapTransferReset(void);
// sv_savexfer.c
typedef struct svStoredFile svStoredFile_t; /* one packed file, kept while an offer or its maker holds it */
svStoredFile_t *SV_KeepPack(gameStorageKind_t kind, cstring_t name, xferPack_t const *pack);
void SV_ReleaseFile(svStoredFile_t *file);
void SV_OfferFile(client_t *client, svStoredFile_t *file);
bool SV_OfferPending(client_t const *client, gameStorageKind_t *kind);
uint32_t SV_SendStorage(gameStorageKind_t kind, cstring_t name, uint32_t clients);
void SV_StorageTransferRequest(netadr_t const *from, uint32_t offset);
void SV_StorageTransferDrop(client_t const *client);
void SV_StorageTransferReset(void);
bool SV_ReplayTransferPending(uint32_t since);
void SV_SaveReady_f(client_t *client, int argc, cstring_t *argv);
// sv_startdata.c
#define BZ_BASELINE_MAX_BYTES 128 // bytes; worst-case svc_spawnbaseline (1) + header (6) + entityStateFields (<= 100); replaces 512 so signon pages pack densely
void SV_WriteBaseline(sizeBuf_t *msg, uint32_t number);
bool SV_OfferStartData(client_t *cl);
void SV_StartDataRequest(netadr_t const *from, uint32_t offset);
void SV_StartDataDrop(client_t const *cl);
void SV_StartDataReset(void);

#endif
