/* test_server_save_transfer.c — a multiplayer save the host sends to a guest's machine (issue #554, 1.29.2 wrote the
 * host's save on both machines; docs/architecture/network.md "Save transfer"). SendStorage offers it on the guest's
 * reliable stream (svc_save_offer); the guest fetches it, packed (#3030), with "getsave", stores it whole in its
 * multiplayer saves' folder and says "saveready". The client on the host's own machine is never offered it, and the
 * bytes are read when offered, so the host may delete its copy at once. */
#include <stdlib.h>
#include <sys/stat.h>
#include <unistd.h>
#include <zlib.h>

#include "test_xfer_link.h"

#define SX_SAVE "sx-save"
#define SX_SIZE (3 * BZ_MAPXFER_BURST * BZ_MAPXFER_CHUNK + 17) // bytes; a little more than three LAN windows

/* <machine>/saves/multiplayer/sx-save.sav<suffix> */
static void sx_file(cstring_t machine, cstring_t suffix, string_t out) {
    T_ASSERT(snprintf(out, MAX_PATHLEN, "%s/saves/multiplayer/" SX_SAVE ".sav%s", machine, suffix) < MAX_PATHLEN);
}

static uint8_t sx_bytes[SX_SIZE]; // what the host's save holds

/* A real save is mostly zeroes: 41 MB of one pack into 844 KB. */
static uint8_t sx_save_byte(uint32_t offset) { return offset % 64 ? 0 : test_link_byte(offset); }

/* A game on the host with its own player (client 0, loopback) and a guest (client 1) on the LAN; the host's save
 * written, its bytes made by `byte`. Returns its CRC-32. */
static uint32_t sx_begin(uint8_t (*byte)(uint32_t)) {
    PATHSTR path;
    FILE *f;

    test_link_begin();
    snprintf(test_link.host, sizeof(test_link.host), "%s", Test_TempPath("savexfer-host"));
    snprintf(test_link.guest, sizeof(test_link.guest), "%s", Test_TempPath("savexfer-guest"));
    FOR_LOOP(i, 2) {
        char dir[MAX_PATHLEN + 32];
        cstring_t const machine = i ? test_link.guest : test_link.host;
        mkdir(machine, 0755);
        snprintf(dir, sizeof(dir), "%s/saves", machine), mkdir(dir, 0755);
        snprintf(dir, sizeof(dir), "%s/saves/multiplayer", machine), mkdir(dir, 0755);
    }
    FOR_LOOP(i, SX_SIZE) sx_bytes[i] = byte(i);
    sx_file(test_link.host, "", path);
    T_NOT_NULL(f = fopen(path, "wb"));
    if (f) {
        T_EQ(fwrite(sx_bytes, 1, SX_SIZE, f), (size_t)SX_SIZE);
        fclose(f);
    }
    test_client_stubs_set_fs_root(test_link.host);
    return (uint32_t)crc32(crc32(0, NULL, 0), sx_bytes, SX_SIZE);
}

static void sx_end(void) {
    PATHSTR path;
    test_link_end();
    FOR_LOOP(i, 2) {
        sx_file(i ? test_link.guest : test_link.host, "", path), remove(path);
        sx_file(i ? test_link.guest : test_link.host, ".part", path), remove(path);
    }
}

/* A finished game in a separate host home, offered to the remote client but not yet fetched. */
uint32_t Test_OfferReplay(void) {
    uint32_t crc = sx_begin(test_link_byte);
    char path[MAX_PATHLEN + 32];
    PATHSTR save;
    snprintf(path, sizeof(path), "%s/replays", test_link.host);
    mkdir(path, 0755);
    snprintf(path, sizeof(path), "%s/replays/LastReplay.owr", test_link.host);
    sx_file(test_link.host, "", save);
    T_EQ(rename(save, path), 0);
    T_EQ(SV_SendStorage(GAME_STORAGE_REPLAY, "LastReplay", 2), 1u);
    remove(path);
    return crc;
}

void Test_EndReplayOffer(void) { sx_end(); }

/* The guest reads an offer the host never made this way: a file of this kind and name, packed so. */
static void sx_offer(gameStorageKind_t kind, cstring_t name, xferPack_t const *pack) {
    uint8_t bytes[128];
    sizeBuf_t msg;
    SZ_Init(&msg, bytes, sizeof(bytes));
    MSG_WriteByte(&msg, kind);
    MSG_WriteString(&msg, name);
    SV_XferOffer(&msg, pack);
    test_client_stubs_set_fs_root(test_link.guest);
    CL_ParseSaveOffer(&msg, true);
    T_EQ(msg.readcount, msg.cursize); /* refused or not, what follows it in the message is read from the right place */
}

/* A host controls the offered label. The guest must refuse arbitrary replay names before requesting any bytes. */
void Test_ReplayGuestOffer(cstring_t name) {
    sx_begin(test_link_byte);
    sx_offer(GAME_STORAGE_REPLAY, name, &(xferPack_t){ .size = 64, .raw = 64, .crc = 1 });
    T_EQ(test_link.count, 0u);
}

/* The guest reads what the host queued on its reliable stream: the offer, as the client's parser hands it on. */
static void sx_offer_reaches_the_guest(void) {
    sizeBuf_t *stream = Netchan_Reliable(&svs.clients[1].netchan);
    stream->readcount = 0;
    T_EQ(MSG_ReadByte(stream), svc_save_offer);
    test_client_stubs_set_fs_root(test_link.guest);
    CL_ParseSaveOffer(stream, true);
    SZ_Clear(stream);
}

/* The host offers its save to the guest, which asks for it. */
static void sx_send(void) {
    T_EQ(SV_SendStorage(GAME_STORAGE_MULTIPLAYER_SAVE, SX_SAVE, 1u << 1), 1u);
    sx_offer_reaches_the_guest();
    T_EQ(test_link.count, 1u); /* the guest's first "getsave" */
}

/* A file's size and CRC-32, 0 and 0 when it is not there. */
static void sx_copy(cstring_t path, uint32_t *size, uint32_t *crc) {
    static uint8_t bytes[SX_SIZE + 1];
    FILE *f;
    *size = *crc = 0;
    if (!(f = fopen(path, "rb"))) return;
    *size = (uint32_t)fread(bytes, 1, sizeof(bytes), f);
    *crc = (uint32_t)crc32(crc32(0, NULL, 0), bytes, *size);
    fclose(f);
}

/* The guest holds the host's save, whole, and nothing else of it. */
static void sx_guest_has(uint32_t crc) {
    PATHSTR path;
    uint32_t size, got;
    sx_file(test_link.guest, "", path);
    sx_copy(path, &size, &got);
    T_EQ(size, (uint32_t)SX_SIZE);
    T_EQ(got, crc);
    sx_file(test_link.guest, ".part", path);
    T_ASSERT(access(path, F_OK) != 0);
}

/* What the host sends a guest it has nothing for: the next datagram, a piece of no bytes. */
static void sx_empty_piece(void) {
    uint32_t size;
    uint8_t const *piece = test_link_next(&size);
    T_EQ(test_link.count, 1u);
    T_EQ(size, 4u + BZ_MAPXFER_HEADER);
    T_EQ(piece[4 + BZ_MAPXFER_TAG_SIZE], 0);
}

TEST(server_save_transfer, the_hosts_save_reaches_the_guests_machine_whole) {
    uint32_t const crc = sx_begin(test_link_byte);

    T_EQ(SV_SendStorage(GAME_STORAGE_MULTIPLAYER_SAVE, SX_SAVE, 0x3u), 1u); /* the host's own player is skipped */
    T_EQ(svs.clients[0].netchan.message.cursize, 0u);
    sx_offer_reaches_the_guest();
    test_link_run(UINT32_MAX);
    T_EQ(test_link.asked, 4u); /* bytes that pack no smaller: three windows and what is left */
    sx_guest_has(crc);
    /* "saveready" goes through the host's real command path, which forgets the offer: asked again, the host says it
     * has nothing for this guest (an empty piece), and the guest, done, takes nothing from it */
    test_client_stubs_set_fs_root(test_link.host);
    sizeBuf_t *sent = Netchan_Reliable(&cls.netchan);
    sent->readcount = 0;
    SV_ParseClientMessage(sent, &svs.clients[1]);
    SV_StorageTransferRequest(&test_link.guest_adr, 0);
    sx_empty_piece();
    test_link_run(UINT32_MAX);
    sx_guest_has(crc);
    sx_end();
}

/* A save took a round trip for every 38 KB: 21.6 s for the 41 MB of one, on a LAN (#3030). It packs into a fiftieth. */
TEST(server_save_transfer, a_save_comes_packed) {
    uint32_t const crc = sx_begin(sx_save_byte);
    sx_send();
    test_link_run(UINT32_MAX);
    sx_guest_has(crc);
    T_EQ(test_link.asked, 1u);
    T_ASSERT(test_link.sent <= 6); /* the request and the pieces; 101 for the bytes as they are */
    sx_end();
}

static void sx_piece_meets(linkFault_t fault, uint32_t piece, uint8_t (*byte)(uint32_t)) {
    uint32_t const crc = sx_begin(byte);
    test_link.fault = fault, test_link.number = 2 + piece; /* the first datagram is the request */
    sx_send();
    test_link_run(UINT32_MAX);
    FOR_LOOP(i, 3) test_link_wait();
    sx_guest_has(crc);
    sx_end();
}

/* A piece that is lost, comes twice, comes after the next ones or comes with a wrong byte: the guest asks again for what
 * it lacks, and keeps no file that is not the host's. */
TEST(server_save_transfer, a_save_survives_what_happens_to_its_pieces) {
    for (linkFault_t fault = LINK_LOST; fault < LINK_FAULTS; fault++) {
        FOR_LOOP(piece, 3) {
            sx_piece_meets(fault, piece, test_link_byte);
            sx_piece_meets(fault, piece, sx_save_byte);
        }
    }
}

/* A few packed bytes can make gigabytes. The guest writes no more than the offer states, and keeps none of a file that
 * goes on after that. */
TEST(server_save_transfer, a_save_longer_than_its_offer_is_refused) {
    PATHSTR path;
    xferPack_t pack;
    sx_begin(sx_save_byte);
    T_ASSERT(SV_XferPack(&pack, sx_bytes, SX_SIZE));
    pack.raw--;
    sx_offer(GAME_STORAGE_MULTIPLAYER_SAVE, SX_SAVE, &pack);
    T_EQ(test_link.count, 1u);
    test_link.count = 0; /* the host of this test holds no such offer: its answer is made here */
    SV_XferAnswer(&test_link.guest_adr, BZ_SAVEXFER_TAG, &pack, 0);
    test_link_run(UINT32_MAX);
    FOR_LOOP(i, 2) {
        sx_file(test_link.guest, i ? ".part" : "", path);
        T_ASSERT(access(path, F_OK) != 0);
    }
    CL_MapTransferFrame(), test_client_realtime += BZ_MAPXFER_RETRY, CL_MapTransferFrame();
    T_EQ(test_link.count, 0u); /* nor does it ask again */
    free(pack.bytes);
    /* sizes no file has are refused before anything is asked for */
    sx_offer(GAME_STORAGE_MULTIPLAYER_SAVE, SX_SAVE, &(xferPack_t){ .size = 0, .raw = 64 });
    sx_offer(GAME_STORAGE_MULTIPLAYER_SAVE, SX_SAVE, &(xferPack_t){ .size = 64, .raw = 0 });
    sx_offer(GAME_STORAGE_MULTIPLAYER_SAVE, SX_SAVE, &(xferPack_t){ .size = 64, .raw = BZ_MAPXFER_MAX_SIZE + 1u });
    T_EQ(test_link.count, 0u);
    sx_end();
}

/* A guest's own save leaves the host's folder once offered (g_mp_save.c): the offer holds the bytes. */
TEST(server_save_transfer, the_offer_outlives_the_hosts_copy) {
    uint32_t const crc = sx_begin(test_link_byte);
    PATHSTR path;

    T_EQ(SV_SendStorage(GAME_STORAGE_MULTIPLAYER_SAVE, SX_SAVE, 1u << 1), 1u);
    sx_file(test_link.host, "", path);
    T_EQ(remove(path), 0);
    sx_offer_reaches_the_guest();
    test_link_run(UINT32_MAX);
    sx_guest_has(crc);
    sx_end();
}

/* A dropped guest's offer goes with it: the next client at its index, from another address, is never sent it. */
TEST(server_save_transfer, a_dropped_guests_offer_is_not_the_next_clients) {
    netadr_t const next = { .type = NA_IP, .ip = { 192, 168, 1, 12 }, .port = htons(6114) };

    sx_begin(test_link_byte);
    T_EQ(SV_SendStorage(GAME_STORAGE_MULTIPLAYER_SAVE, SX_SAVE, 1u << 1), 1u);
    SV_StorageTransferDrop(&svs.clients[1]);
    svs.clients[1].state = cs_connected, svs.clients[1].netchan.remote_address = next;
    SV_StorageTransferRequest(&next, 0);
    sx_empty_piece(); /* nothing is offered to it */
    /* nor does a kind other than a multiplayer save, or a name with a folder in it, go anywhere */
    T_EQ(SV_SendStorage(GAME_STORAGE_SAVE, SX_SAVE, 1u << 1), 0u);
    T_EQ(SV_SendStorage(GAME_STORAGE_MULTIPLAYER_SAVE, "../" SX_SAVE, 1u << 1), 0u);
    T_EQ(SV_SendStorage(GAME_STORAGE_REPLAY, "../LastReplay", 1u << 1), 0u);
    sx_end();
}

/* The game's replay (#948): 1.29.2's guest kept the game's LastReplay.w3g. Here the host sends the LastReplay it
 * recorded, every player's view in it, and it becomes the guest's LastReplay.owr in place of the guest's last one. */
TEST(server_save_transfer, the_hosts_replay_becomes_the_guests_last_replay) {
    uint32_t const crc = sx_begin(test_link_byte);
    uint32_t size, got;
    char replay[2][MAX_PATHLEN + 32];
    PATHSTR save;
    FILE *f;

    FOR_LOOP(i, 2) {
        cstring_t const machine = i ? test_link.guest : test_link.host;
        snprintf(replay[i], sizeof(replay[i]), "%s/replays", machine), mkdir(replay[i], 0755);
        snprintf(replay[i], sizeof(replay[i]), "%s/replays/LastReplay.owr", machine);
    }
    sx_file(test_link.host, "", save);
    T_EQ(rename(save, replay[0]), 0);
    T_NOT_NULL(f = fopen(replay[1], "wb"));
    if (f) fputs("the guest's last game", f), fclose(f);
    T_EQ(SV_SendStorage(GAME_STORAGE_REPLAY, "LastReplay", 0x3u), 1u); /* the host's own player is skipped */
    T_EQ(svs.clients[0].netchan.message.cursize, 0u);
    sx_offer_reaches_the_guest();
    T_ASSERT(!CL_ReceivedReplay());
    test_link_run(UINT32_MAX);
    T_ASSERT(CL_ReceivedReplay());
    sx_copy(replay[1], &size, &got);
    T_EQ(size, (uint32_t)SX_SIZE);
    T_EQ(got, crc);
    FOR_LOOP(i, 2) remove(replay[i]);
    sx_end();
    T_ASSERT(!CL_ReceivedReplay());
}
