/* test_server_save_transfer.c — a multiplayer save the host sends to a guest's machine (issue #554, 1.29.2 wrote the
 * host's save on both machines; docs/architecture/network.md "Save transfer"). SendStorage offers it on the guest's
 * reliable stream (svc_save_offer); the guest fetches it with "getsave", stores it whole in its multiplayer saves'
 * folder and says "saveready". The client on the host's own machine is never offered it, and the bytes are read when
 * offered, so the host may delete its copy at once. */
#include <string.h>
#include <stdlib.h>
#include <arpa/inet.h>
#include <sys/stat.h>
#include <unistd.h>
#include <zlib.h>

#include "test.h"
#include "common/shared.h"
#include "../../../common/net.h"
#include "../../../client/client.h"
#include "server/server.h"

#define SX_SAVE "sx-save"
#define SX_SIZE (3 * BZ_MAPXFER_BURST * BZ_MAPXFER_CHUNK + 17) // bytes; three LAN windows and a short last piece
#define SX_SLOTS (BZ_MAPXFER_BURST + 2)                         // datagrams in flight: one window and a request
#define SX_DATAGRAM (4 + BZ_MAPXFER_HEADER + BZ_MAPXFER_CHUNK)  // bytes; the out-of-band marker and a full piece

void test_client_stubs_set_fs_root(cstring_t root);

/* The connectionless datagrams between the host and the guest, each machine's folder and address. */
static struct {
    uint32_t head, count, other;
    NETSOURCE src[SX_SLOTS];
    uint32_t size[SX_SLOTS];
    uint8_t data[SX_SLOTS][SX_DATAGRAM];
    PATHSTR host, guest;
    netadr_t host_adr, guest_adr;
} sx;

static void sx_hook(NETSOURCE netsrc, int length, void const *data, netadr_t to) {
    int32_t marker = 0;
    (void)to;
    if (length >= 4) memcpy(&marker, data, sizeof(marker));
    if (marker != -1 || length > SX_DATAGRAM || sx.count == SX_SLOTS) {
        sx.other++;
        return;
    }
    uint32_t const i = (sx.head + sx.count++) % SX_SLOTS;
    sx.src[i] = netsrc, sx.size[i] = (uint32_t)length, memcpy(sx.data[i], data, (size_t)length);
}

/* Hand every queued datagram to the other machine, in order, until none is left. */
static void sx_pump(void) {
    static uint8_t copy[SX_DATAGRAM];
    while (sx.count) {
        uint32_t const i = sx.head;
        NETSOURCE const src = sx.src[i];
        sizeBuf_t msg = { .data = copy, .maxsize = sizeof(copy), .cursize = sx.size[i] };
        memcpy(copy, sx.data[i], sx.size[i]);
        sx.head = (sx.head + 1) % SX_SLOTS, sx.count--;
        if (src == NS_CLIENT) test_client_stubs_set_fs_root(sx.host), SV_ConnectionlessPacket(&sx.guest_adr, &msg);
        else test_client_stubs_set_fs_root(sx.guest), (void)CL_MapTransferPacket(&sx.host_adr, &msg);
    }
}

/* <machine>/saves/multiplayer/sx-save.sav<suffix> */
static void sx_file(cstring_t machine, cstring_t suffix, string_t out) {
    T_ASSERT(snprintf(out, MAX_PATHLEN, "%s/saves/multiplayer/" SX_SAVE ".sav%s", machine, suffix) < MAX_PATHLEN);
}

/* A game on the host with its own player (client 0, loopback) and a guest (client 1) on the LAN; the host's save
 * written, every byte depending on its offset. Returns its CRC-32. */
static uint32_t sx_begin(void) {
    static uint8_t bytes[SX_SIZE];
    PATHSTR path;
    FILE *f;

    memset(&sx, 0, sizeof(sx));
    snprintf(sx.host, sizeof(sx.host), "%s", Test_TempPath("savexfer-host"));
    snprintf(sx.guest, sizeof(sx.guest), "%s", Test_TempPath("savexfer-guest"));
    FOR_LOOP(i, 2) {
        char dir[MAX_PATHLEN + 32];
        cstring_t const machine = i ? sx.guest : sx.host;
        mkdir(machine, 0755);
        snprintf(dir, sizeof(dir), "%s/saves", machine), mkdir(dir, 0755);
        snprintf(dir, sizeof(dir), "%s/saves/multiplayer", machine), mkdir(dir, 0755);
    }
    sx.host_adr = (netadr_t){ .type = NA_IP, .ip = { 192, 168, 1, 10 }, .port = htons(6112) };
    sx.guest_adr = (netadr_t){ .type = NA_IP, .ip = { 192, 168, 1, 11 }, .port = htons(6113) };
    memset(&sv, 0, sizeof(sv)), memset(&svs, 0, sizeof(svs));
    sv.state = ss_game, svs.num_clients = 2;
    FOR_LOOP(i, 2) {
        client_t *client = &svs.clients[i];
        client->state = cs_spawned;
        client->netchan.remote_address = i ? sx.guest_adr : (netadr_t){ .type = NA_LOOPBACK };
        SZ_Init(&client->netchan.message, client->netchan.message_buf, MAX_MSGLEN);
        snprintf(client->name, sizeof(client->name), "%s", i ? "Guest" : "Host");
    }
    FOR_LOOP(i, SX_SIZE) bytes[i] = (uint8_t)((i * 2654435761u) >> 24);
    sx_file(sx.host, "", path);
    T_NOT_NULL(f = fopen(path, "wb"));
    if (f) {
        T_EQ(fwrite(bytes, 1, SX_SIZE, f), (size_t)SX_SIZE);
        fclose(f);
    }
    NET_SetPacketHook(sx_hook);
    CL_MapTransferReset();
    cls.state = ca_active;
    cls.netchan.remote_address = sx.host_adr;
    SZ_Init(&cls.netchan.message, cls.netchan.message_buf, MAX_MSGLEN);
    return (uint32_t)crc32(crc32(0, NULL, 0), bytes, SX_SIZE);
}

static void sx_end(void) {
    PATHSTR path;
    CL_MapTransferReset();
    SV_StorageTransferReset();
    NET_SetPacketHook(NULL);
    test_client_stubs_set_fs_root(NULL);
    FOR_LOOP(i, 2) {
        sx_file(i ? sx.guest : sx.host, "", path), remove(path);
        sx_file(i ? sx.guest : sx.host, ".part", path), remove(path);
    }
    cls.state = ca_disconnected;
    memset(&svs, 0, sizeof(svs));
}

/* A finished game in a separate host home, offered to the remote client but not yet fetched. */
uint32_t Test_OfferReplay(void) {
    uint32_t crc = sx_begin();
    char path[MAX_PATHLEN + 32];
    PATHSTR save;
    snprintf(path, sizeof(path), "%s/replays", sx.host);
    mkdir(path, 0755);
    snprintf(path, sizeof(path), "%s/replays/LastReplay.owr", sx.host);
    sx_file(sx.host, "", save);
    T_EQ(rename(save, path), 0);
    test_client_stubs_set_fs_root(sx.host);
    T_EQ(SV_SendStorage(GAME_STORAGE_REPLAY, "LastReplay", 2), 1u);
    remove(path);
    return crc;
}

void Test_EndReplayOffer(void) { sx_end(); }

/* A host controls the offered label. The guest must refuse arbitrary replay names before requesting any bytes. */
void Test_ReplayGuestOffer(cstring_t name) {
    uint8_t bytes[128];
    sizeBuf_t msg;
    sx_begin();
    test_client_stubs_set_fs_root(sx.guest);
    SZ_Init(&msg, bytes, sizeof(bytes));
    MSG_WriteByte(&msg, GAME_STORAGE_REPLAY);
    MSG_WriteString(&msg, name);
    CL_ParseSaveOffer(&msg, true);
    T_EQ(sx.count, 0u);
}

/* The guest reads what the host queued on its reliable stream: the offer, as the client's parser hands it on. */
static void sx_offer_reaches_the_guest(void) {
    sizeBuf_t *stream = Netchan_Reliable(&svs.clients[1].netchan);
    stream->readcount = 0;
    T_EQ(MSG_ReadByte(stream), svc_save_offer);
    test_client_stubs_set_fs_root(sx.guest);
    CL_ParseSaveOffer(stream, true);
    SZ_Clear(stream);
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

/* The guest's copy of the save. */
static void sx_guest_copy(uint32_t *size, uint32_t *crc) {
    PATHSTR path;
    sx_file(sx.guest, "", path);
    sx_copy(path, size, crc);
}

TEST(server_save_transfer, the_hosts_save_reaches_the_guests_machine_whole) {
    uint32_t const crc = sx_begin();
    uint32_t size, got;
    PATHSTR part;

    test_client_stubs_set_fs_root(sx.host);
    T_EQ(SV_SendStorage(GAME_STORAGE_MULTIPLAYER_SAVE, SX_SAVE, 0x3u), 1u); /* the host's own player is skipped */
    T_EQ(svs.clients[0].netchan.message.cursize, 0u);
    sx_offer_reaches_the_guest();
    T_EQ(sx.count, 1u); /* the guest's first "getsave" */
    sx_pump();
    sx_guest_copy(&size, &got);
    T_EQ(size, (uint32_t)SX_SIZE);
    T_EQ(got, crc);
    sx_file(sx.guest, ".part", part);
    T_ASSERT(access(part, F_OK) != 0);
    /* "saveready" goes through the host's real command path, which forgets the offer: asked again, the host says it
     * has nothing for this guest (an empty piece), and the guest, done, takes nothing from it */
    test_client_stubs_set_fs_root(sx.host);
    sizeBuf_t *sent = Netchan_Reliable(&cls.netchan);
    sent->readcount = 0;
    SV_ParseClientMessage(sent, &svs.clients[1]);
    SV_StorageTransferRequest(&sx.guest_adr, 0);
    T_EQ(sx.count, 1u);
    T_EQ(sx.size[sx.head], 4u + BZ_MAPXFER_HEADER);
    T_EQ(sx.data[sx.head][4 + BZ_MAPXFER_TAG_SIZE], 0);
    sx_pump();
    sx_guest_copy(&size, &got);
    T_EQ(got, crc);
    sx_end();
}

/* A guest's own save leaves the host's folder once offered (g_mp_save.c): the offer holds the bytes. */
TEST(server_save_transfer, the_offer_outlives_the_hosts_copy) {
    uint32_t const crc = sx_begin();
    uint32_t size, got;
    PATHSTR path;

    test_client_stubs_set_fs_root(sx.host);
    T_EQ(SV_SendStorage(GAME_STORAGE_MULTIPLAYER_SAVE, SX_SAVE, 1u << 1), 1u);
    sx_file(sx.host, "", path);
    T_EQ(remove(path), 0);
    sx_offer_reaches_the_guest();
    sx_pump();
    sx_guest_copy(&size, &got);
    T_EQ(size, (uint32_t)SX_SIZE);
    T_EQ(got, crc);
    sx_end();
}

/* A dropped guest's offer goes with it: the next client at its index, from another address, is never sent it. */
TEST(server_save_transfer, a_dropped_guests_offer_is_not_the_next_clients) {
    netadr_t const next = { .type = NA_IP, .ip = { 192, 168, 1, 12 }, .port = htons(6114) };

    sx_begin();
    test_client_stubs_set_fs_root(sx.host);
    T_EQ(SV_SendStorage(GAME_STORAGE_MULTIPLAYER_SAVE, SX_SAVE, 1u << 1), 1u);
    SV_StorageTransferDrop(&svs.clients[1]);
    svs.clients[1].state = cs_connected, svs.clients[1].netchan.remote_address = next;
    sx.count = 0, sx.head = 0;
    SV_StorageTransferRequest(&next, 0);
    T_EQ(sx.count, 1u);
    T_EQ(sx.size[sx.head], 4u + BZ_MAPXFER_HEADER); /* the empty piece: nothing is offered to it */
    /* nor does a kind other than a multiplayer save, or a name with a folder in it, go anywhere */
    T_EQ(SV_SendStorage(GAME_STORAGE_SAVE, SX_SAVE, 1u << 1), 0u);
    T_EQ(SV_SendStorage(GAME_STORAGE_MULTIPLAYER_SAVE, "../" SX_SAVE, 1u << 1), 0u);
    T_EQ(SV_SendStorage(GAME_STORAGE_REPLAY, "../LastReplay", 1u << 1), 0u);
    sx_end();
}

/* The game's replay (#948): 1.29.2's guest kept the game's LastReplay.w3g. Here the host sends the LastReplay it
 * recorded, every player's view in it, and it becomes the guest's LastReplay.owr in place of the guest's last one. */
TEST(server_save_transfer, the_hosts_replay_becomes_the_guests_last_replay) {
    uint32_t const crc = sx_begin();
    uint32_t size, got;
    char replay[2][MAX_PATHLEN + 32];
    PATHSTR save;
    FILE *f;

    FOR_LOOP(i, 2) {
        snprintf(replay[i], sizeof(replay[i]), "%s/replays", i ? sx.guest : sx.host), mkdir(replay[i], 0755);
        snprintf(replay[i], sizeof(replay[i]), "%s/replays/LastReplay.owr", i ? sx.guest : sx.host);
    }
    sx_file(sx.host, "", save);
    T_EQ(rename(save, replay[0]), 0);
    T_NOT_NULL(f = fopen(replay[1], "wb"));
    if (f) fputs("the guest's last game", f), fclose(f);
    test_client_stubs_set_fs_root(sx.host);
    T_EQ(SV_SendStorage(GAME_STORAGE_REPLAY, "LastReplay", 0x3u), 1u); /* the host's own player is skipped */
    T_EQ(svs.clients[0].netchan.message.cursize, 0u);
    sx_offer_reaches_the_guest();
    T_ASSERT(!CL_ReceivedReplay());
    sx_pump();
    T_ASSERT(CL_ReceivedReplay());
    sx_copy(replay[1], &size, &got);
    T_EQ(size, (uint32_t)SX_SIZE);
    T_EQ(got, crc);
    FOR_LOOP(i, 2) remove(replay[i]);
    sx_end();
    T_ASSERT(!CL_ReceivedReplay());
}
