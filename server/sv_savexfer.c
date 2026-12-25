/*
 * sv_savexfer.c - a stored file sent to the machines of some clients (docs/architecture/network.md, "Save
 * transfer"): a multiplayer save the game copies to its players' machines with SendStorage, as 1.29.2 wrote the
 * host's save on every machine and a guest's on that guest's alone, and the game's replay, which 1.29.2's guests
 * recorded for themselves. The file is read and packed once, when offered, and its
 * bytes are shared by every offer of it, so the game may delete the host's copy at once. Each client fetches its
 * offer with connectionless "getsave" requests, answered as "getmap" is (sv_xfer.c), and says "saveready <crc>" once
 * it holds the file, which lets the host forget it. A copy of the running game for the machine that hosts it next
 * goes the same way without being a file (sv_handover.c).
 */

#include "server.h"

#include <stdlib.h>

#define REPLAY_EXIT_WAIT_MS 2000 // ms an exit waits for guests still fetching the replay, every screen black; about 4 MB
                                 // on a good LAN, and a guest that gets no further keeps the recording it made itself

/* One file, packed, and how many hold it: the offers of it, and whoever made it until SV_ReleaseFile. */
struct svStoredFile {
    uint32_t refs;
    gameStorageKind_t kind;
    PATHSTR name;
    xferPack_t pack;
};

/* The file each client is offered, by client index, with the address it was offered to: a getsave is connectionless,
 * and a client index taken by someone else since must not get it. */
static struct {
    netadr_t to;
    svStoredFile_t *file;
} sv_offers[MAX_CLIENTS];

/* A file to offer from packed bytes, which are its own from now on. The caller holds it until SV_ReleaseFile. */
svStoredFile_t *SV_KeepPack(gameStorageKind_t kind, cstring_t name, xferPack_t const *pack) {
    svStoredFile_t *file = MemAlloc(sizeof(*file));
    file->refs = 1, file->kind = kind, file->pack = *pack;
    snprintf(file->name, sizeof(file->name), "%s", name);
    return file;
}

void SV_ReleaseFile(svStoredFile_t *file) {
    if (file && !--file->refs) free(file->pack.bytes), MemFree(file);
}

static void SV_ClearOffer(uint32_t i) {
    SV_ReleaseFile(sv_offers[i].file);
    memset(&sv_offers[i], 0, sizeof(sv_offers[i]));
}

/* Whether a client still fetches what it was offered, and what kind of file that is. */
bool SV_OfferPending(client_t const *client, gameStorageKind_t *kind) {
    svStoredFile_t const *file = sv_offers[client - svs.clients].file;
    if (file) *kind = file->kind;
    return file != NULL;
}

/* Offers a file to a client on another machine, in place of one it has not fetched yet. */
void SV_OfferFile(client_t *client, svStoredFile_t *file) {
    uint32_t const i = (uint32_t)(client - svs.clients);
    /* TODO: one offer per client; a second save before the first arrived was not seen (each player saves once). */
    if (sv_offers[i].file)
        fprintf(stderr, "SV_SendStorage: %s replaces %s for %s before it arrived\n", file->name, sv_offers[i].file->name,
                client->name);
    SV_ClearOffer(i);
    sv_offers[i].to = client->netchan.remote_address, sv_offers[i].file = file, file->refs++;
    /* Fix (#2997): it went out once, and a guest that lost it never asked for its save. */
    sizeBuf_t *msg = Netchan_Reliable(&client->netchan);
    MSG_WriteByte(msg, svc_save_offer);
    MSG_WriteByte(msg, file->kind);
    MSG_WriteString(msg, file->name);
    SV_XferOffer(msg, &file->pack);
    fprintf(stderr, "SV_SendStorage: offering %s (%u bytes, %u packed) to %s\n", file->name, (unsigned)file->pack.raw,
            (unsigned)file->pack.size, client->name);
}

void SV_StorageTransferReset(void) { FOR_LOOP(i, MAX_CLIENTS) SV_ClearOffer(i); }

/* Whether an exit asked for at `since` (svs.realtime) still waits for a guest's replay. The first Continue used to tear
 * down the server mid-transfer, then it waited for as long as pieces kept coming: the replay of a long game over a slow
 * link held the host and every guest on a black screen for minutes (#3240). Now it answers getsave a moment longer. */
bool SV_ReplayTransferPending(uint32_t since) {
    FOR_LOOP(i, MAX_CLIENTS) {
        if (!sv_offers[i].file || sv_offers[i].file->kind != GAME_STORAGE_REPLAY) continue;
        if (svs.realtime - since < REPLAY_EXIT_WAIT_MS) return true;
        fprintf(stderr, "SV_StorageTransfer: the game ends before %s has the replay\n", svs.clients[i].name);
        SV_ClearOffer(i);
    }
    return false;
}

void SV_StorageTransferDrop(client_t const *client) {
    if (client >= svs.clients && client < svs.clients + MAX_CLIENTS) SV_ClearOffer((uint32_t)(client - svs.clients));
}

/* The multiplayer save or replay named, whole and packed; NULL (logged) when it cannot be read or no transfer could
 * carry it. A save went out as it lies on disk, 39 to 58 MB that pack to a fortieth of it: 41 MB took 20 s even from
 * one program to another on the same machine (#3030). */
static svStoredFile_t *SV_ReadStoredFile(gameStorageKind_t kind, cstring_t name) {
    PATHSTR path;
    svStoredFile_t *file = NULL;
    uint8_t *bytes = NULL;
    xferPack_t pack;
    long size = 0;
    FILE *disk;

    if (kind == GAME_STORAGE_REPLAY) FS_ReplayPath(name, false, path, sizeof(path));
    else FS_MultiplayerSavePath(name, path, sizeof(path));
    if (!path[0] || !(disk = fopen(path, "rb"))) {
        fprintf(stderr, "SV_SendStorage: cannot open %s\n", path[0] ? path : name);
        return NULL;
    }
    if (!fseek(disk, 0, SEEK_END) && (size = ftell(disk)) > 0 && (unsigned long)size <= BZ_MAPXFER_MAX_SIZE &&
        !fseek(disk, 0, SEEK_SET) && (bytes = malloc((size_t)size)) &&
        fread(bytes, 1, (size_t)size, disk) == (size_t)size) {
        if (SV_XferPack(&pack, bytes, (uint32_t)size)) file = SV_KeepPack(kind, name, &pack);
    } else
        fprintf(stderr, "SV_SendStorage: cannot read %s (%ld bytes)\n", path, size);
    free(bytes);
    fclose(disk);
    return file;
}

/* The game's SendStorage: offer the multiplayer save or the replay to each client of the mask that plays on another
 * machine. A new offer replaces one the client has not fetched yet. */
uint32_t SV_SendStorage(gameStorageKind_t kind, cstring_t name, uint32_t clients) {
    svStoredFile_t *file = NULL;
    uint32_t sent = 0;

    if ((kind != GAME_STORAGE_MULTIPLAYER_SAVE && kind != GAME_STORAGE_REPLAY) || !name || !*name || !strcmp(name, ".") || !strcmp(name, "..") ||
        strpbrk(name, "/\\")) {
        fprintf(stderr, "SV_SendStorage: refused to send %s\n", name ? name : "(null)");
        return 0;
    }
    FOR_LOOP(i, MIN(svs.num_clients, (uint32_t)MAX_CLIENTS)) {
        client_t *client = &svs.clients[i];
        if (!(clients & (1u << i)) || client->state < cs_connected ||
            client->netchan.remote_address.type == NA_LOOPBACK) continue;
        /* Fix (#2210): a multiplayer save is the world as it is now, and a delayed observer got it at once. A replay
         * comes at the game's end, when the delay hides nothing more. */
        if (kind == GAME_STORAGE_MULTIPLAYER_SAVE && SV_Delayed(client)) {
            fprintf(stderr, "SV_SendStorage: %s watches with a delay and is not offered %s\n", client->name, name);
            continue;
        }
        if (!file && !(file = SV_ReadStoredFile(kind, name))) return 0;
        SV_OfferFile(client, file);
        sent++;
    }
    SV_ReleaseFile(file);
    return sent;
}

/* Answers one "getsave" with a window of the file offered to that address; an empty piece when none is. */
void SV_StorageTransferRequest(netadr_t const *from, uint32_t offset) {
    if (!from || !SV_ClientForAddress(from)) return;
    FOR_LOOP(i, MAX_CLIENTS) {
        if (!sv_offers[i].file || !NET_CompareAdr(from, &sv_offers[i].to)) continue;
        SV_XferAnswer(from, BZ_SAVEXFER_TAG, &sv_offers[i].file->pack, offset);
        return;
    }
    fprintf(stderr, "SV_StorageTransfer: %s asks for a save it is not offered\n", NET_AdrToString(from));
    SV_XferAnswer(from, BZ_SAVEXFER_TAG, &(xferPack_t){ 0 }, 0);
}

/* "saveready <crc>": the client holds the file it was offered, its CRC-32 as it stored it. 0 instead means that its
 * machine will not go on with the game: it refuses the copy, or could not use the one it has. */
void SV_SaveReady_f(client_t *client, int argc, cstring_t *argv) {
    uint32_t const i = client ? (uint32_t)(client - svs.clients) : MAX_CLIENTS;
    svStoredFile_t const *file = i < MAX_CLIENTS ? sv_offers[i].file : NULL;

    if (i >= MAX_CLIENTS || argc < 2) return;
    bool const whole = file && (uint32_t)strtoul(argv[1], NULL, 16) == file->pack.crc;
    if (file ? file->kind == GAME_STORAGE_HOST_COPY : !strcmp(argv[1], "0")) {
        SV_ClearOffer(i);
        SV_HandoverAnswer(client, whole);
        return;
    }
    if (!file) return;
    if (!whole) {
        fprintf(stderr, "SV_StorageTransfer: %s stored %s with crc %s, not %08x\n", client->name, file->name, argv[1],
                (unsigned)file->pack.crc);
        return;
    }
    gameStorageKind_t kind = file->kind;
    fprintf(stderr, "SV_StorageTransfer: %s has the save %s\n", client->name, file->name);
    SV_ClearOffer(i);
    if (client->edict) ge->ClientStorageReady(client->edict, kind);
}
