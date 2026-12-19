/* test_server_replay_host_lost.c — a LAN guest whose host goes away before the host's replay has arrived keeps its
 * own recording of the game (issue #948, docs/architecture/replays.md "The host's copy on the guest"). The guest's
 * recorder closed LastReplay.owr when the host offered its copy; the copy comes in pieces into LastReplay.owr.part and
 * replaces it only once whole. Here the host's pieces stop after the first window, because the host is lost or
 * stalls, and the guest's file must still be its own recording, which loads and plays to its last action. */
#include <string.h>
#include <arpa/inet.h>
#include <sys/stat.h>
#include <zlib.h>

#include "test.h"
#include "common/shared.h"
#include "../../../common/net.h"
#include "../../../common/replay.h"
#include "../../../client/client.h"
#include "../../../client/cl_session.h"
#include "server/server.h"

void test_client_stubs_set_fs_root(cstring_t root);

#define RHL_SIZE (3 * BZ_MAPXFER_BURST * BZ_MAPXFER_CHUNK + 17) // bytes of the host's replay; three LAN windows and a short last piece
#define RHL_SLOTS (BZ_MAPXFER_BURST + 2)                         // datagrams in flight: one window and a request
#define RHL_DATAGRAM (4 + BZ_MAPXFER_HEADER + BZ_MAPXFER_CHUNK)  // bytes; the out-of-band marker and a full piece
#define RHL_TICKS 40                                            // server frames in the guest's own recording
#define RHL_ACTION "the guest's last order"                     // the event of its last frame, what playback must reach

/* The connectionless datagrams between the two machines, each one's home and address. The guest's home is
 * test_server_replay.c's FS_UserPath, where its recorder writes; the host's is apart. */
static struct {
    uint32_t head, count;
    NETSOURCE src[RHL_SLOTS];
    uint32_t size[RHL_SLOTS];
    uint8_t data[RHL_SLOTS][RHL_DATAGRAM];
    PATHSTR host, guest;
    netadr_t host_adr, guest_adr;
} rhl;

static replayRecording_t rhl_rec;

static void rhl_hook(NETSOURCE netsrc, int length, void const *data, netadr_t to) {
    int32_t marker = 0;
    (void)to;
    if (length >= 4) memcpy(&marker, data, sizeof(marker));
    T_ASSERT(marker == -1 && length <= RHL_DATAGRAM && rhl.count < RHL_SLOTS);
    if (marker != -1 || length > RHL_DATAGRAM || rhl.count == RHL_SLOTS) return;
    uint32_t const i = (rhl.head + rhl.count++) % RHL_SLOTS;
    rhl.src[i] = netsrc, rhl.size[i] = (uint32_t)length, memcpy(rhl.data[i], data, (size_t)length);
}

/* Hand at most `limit` queued datagrams to the other machine, in order; returns how many went. */
static uint32_t rhl_pump(uint32_t limit) {
    static uint8_t copy[RHL_DATAGRAM];
    uint32_t sent = 0;
    for (; rhl.count && sent < limit; sent++) {
        uint32_t const i = rhl.head;
        NETSOURCE const src = rhl.src[i];
        sizeBuf_t msg = { .data = copy, .maxsize = sizeof(copy), .cursize = rhl.size[i] };
        memcpy(copy, rhl.data[i], rhl.size[i]);
        rhl.head = (rhl.head + 1) % RHL_SLOTS, rhl.count--;
        if (src == NS_CLIENT) test_client_stubs_set_fs_root(rhl.host), SV_ConnectionlessPacket(&rhl.guest_adr, &msg);
        else test_client_stubs_set_fs_root(rhl.guest), (void)CL_MapTransferPacket(&rhl.host_adr, &msg);
    }
    return sent;
}

/* <machine>/replays/LastReplay.owr<suffix> */
static void rhl_file(cstring_t machine, cstring_t suffix, string_t out) {
    T_ASSERT(snprintf(out, MAX_PATHLEN, "%s/" BZ_REPLAY_DIR "/" BZ_REPLAY_LAST "%s", machine, suffix) < MAX_PATHLEN);
}

/* A file's size and CRC-32, 0 and 0 when it is not there. */
static void rhl_crc(cstring_t path, uint32_t *size, uint32_t *crc) {
    static uint8_t bytes[RHL_SIZE + 1];
    FILE *f;
    *size = *crc = 0;
    if (!(f = fopen(path, "rb"))) return;
    *size = (uint32_t)fread(bytes, 1, sizeof(bytes), f);
    *crc = (uint32_t)crc32(crc32(0, NULL, 0), bytes, *size);
    fclose(f);
}

/* The guest's own recording, as its recorder closes it at the host's offer: one perspective, a begin and an event
 * each frame, RHL_ACTION the last. */
static void rhl_record_guest(void) {
    replayHeader_t hdr = { .flags = REPLAY_FLAG_GUEST, .num_perspectives = 1 };
    snprintf(hdr.map, sizeof(hdr.map), "Maps/Guest.w3m");
    snprintf(hdr.perspectives[0].name, sizeof(hdr.perspectives[0].name), "Guest");
    memset(&rhl_rec, 0, sizeof(rhl_rec));
    T_ASSERT(Replay_Begin(&rhl_rec, &hdr));
    Replay_Tick(&rhl_rec, 0, 0);
    Replay_Write(&rhl_rec.writer, REPLAY_REC_BEGIN, 0, 0, "begin", 5);
    FOR_LOOP(t, RHL_TICKS) {
        cstring_t const event = t + 1 == RHL_TICKS ? RHL_ACTION : "frame";
        Replay_Tick(&rhl_rec, (t + 1) * FRAMETIME, t + 1);
        Replay_Write(&rhl_rec.writer, REPLAY_REC_EVENTS, 0, 0, event, (uint32_t)strlen(event) + 1);
    }
    T_ASSERT(Replay_End(&rhl_rec, true));
}

/* Playback: the last event a viewer applies when it seeks the guest's perspective to its end. */
static void rhl_visit(replayEntry_t const *entry, uint8_t const *data, void *ctx) {
    if (entry->type == REPLAY_REC_EVENTS) snprintf(ctx, MAX_PATHLEN, "%.*s", (int)entry->size, (char const *)data);
}

/* The guest's LastReplay is its own recording, whole, and plays through to its last action. */
static void rhl_guest_keeps_its_own(uint32_t want_size, uint32_t want_crc) {
    PATHSTR path, last = "";
    replay_t rp;
    uint32_t size, crc;
    rhl_file(rhl.guest, "", path);
    rhl_crc(path, &size, &crc);
    T_EQ(size, want_size);
    T_EQ(crc, want_crc);
    T_ASSERT(!CL_ReceivedReplay()); /* the score screen's Save Replay waits for the host's copy */
    T_ASSERT(Replay_Load(&rp, path));
    T_EQ(rp.header.flags, (uint32_t)(REPLAY_FLAG_GUEST | REPLAY_FLAG_COMPLETE));
    T_EQ(rp.header.duration, (uint32_t)(RHL_TICKS * FRAMETIME));
    T_ASSERT(Replay_Seek(&rp, 0, REPLAY_VIEW_FOG, rp.header.start + rp.header.duration, rhl_visit, last) > 0);
    T_STREQ(last, RHL_ACTION);
    Replay_Free(&rp);
}

/* The game on the host with its own player (client 0, loopback) and the guest (client 1); the guest's recording
 * closed and the host's replay, RHL_SIZE bytes, offered and read by the guest's parser. Returns the guest's file's
 * size and CRC in *size and *crc and the host's replay's CRC. */
static uint32_t rhl_begin(uint32_t *size, uint32_t *crc) {
    static uint8_t bytes[RHL_SIZE];
    PATHSTR path;
    FILE *f;

    memset(&rhl, 0, sizeof(rhl));
    snprintf(rhl.host, sizeof(rhl.host), "%s", Test_TempPath("replay-lost-host"));
    snprintf(rhl.guest, sizeof(rhl.guest), "%s", Test_TempPath("replay-home"));
    FOR_LOOP(i, 2) {
        char dir[MAX_PATHLEN + 32];
        mkdir(i ? rhl.guest : rhl.host, 0755);
        snprintf(dir, sizeof(dir), "%s/" BZ_REPLAY_DIR, i ? rhl.guest : rhl.host), mkdir(dir, 0755);
    }
    rhl.host_adr = (netadr_t){ .type = NA_IP, .ip = { 192, 168, 1, 10 }, .port = htons(6112) };
    rhl.guest_adr = (netadr_t){ .type = NA_IP, .ip = { 192, 168, 1, 11 }, .port = htons(6113) };
    rhl_record_guest();
    rhl_file(rhl.guest, "", path);
    rhl_crc(path, size, crc);
    T_ASSERT(*size > 0);
    memset(&sv, 0, sizeof(sv)), memset(&svs, 0, sizeof(svs));
    sv.state = ss_game, svs.num_clients = 2;
    FOR_LOOP(i, 2) {
        client_t *client = &svs.clients[i];
        client->state = cs_spawned;
        client->netchan.remote_address = i ? rhl.guest_adr : (netadr_t){ .type = NA_LOOPBACK };
        SZ_Init(&client->netchan.message, client->netchan.message_buf, MAX_MSGLEN);
        snprintf(client->name, sizeof(client->name), "%s", i ? "Guest" : "Host");
    }
    FOR_LOOP(i, RHL_SIZE) bytes[i] = (uint8_t)((i * 2654435761u) >> 24);
    rhl_file(rhl.host, "", path);
    T_NOT_NULL(f = fopen(path, "wb"));
    if (f) {
        T_EQ(fwrite(bytes, 1, RHL_SIZE, f), (size_t)RHL_SIZE);
        fclose(f);
    }
    NET_SetPacketHook(rhl_hook);
    CL_MapTransferReset();
    cls.state = ca_active;
    cls.netchan.remote_address = rhl.host_adr;
    SZ_Init(&cls.netchan.message, cls.netchan.message_buf, MAX_MSGLEN);
    test_client_stubs_set_fs_root(rhl.host);
    T_EQ(SV_SendStorage(GAME_STORAGE_REPLAY, "LastReplay", 0x2u), 1u);
    sizeBuf_t *stream = Netchan_Reliable(&svs.clients[1].netchan);
    stream->readcount = 0;
    T_EQ(MSG_ReadByte(stream), svc_save_offer);
    test_client_stubs_set_fs_root(rhl.guest);
    CL_ParseSaveOffer(stream, true);
    SZ_Clear(stream);
    T_EQ(rhl.count, 1u); /* the guest asked for the first window */
    return (uint32_t)crc32(crc32(0, NULL, 0), bytes, RHL_SIZE);
}

/* The request and the first window's pieces: the guest holds a nonfinal part of the host's copy. */
static void rhl_first_window(void) {
    PATHSTR part;
    struct stat st;
    T_EQ(rhl_pump(1 + BZ_MAPXFER_BURST), (uint32_t)(1 + BZ_MAPXFER_BURST));
    T_EQ(rhl.count, 1u); /* the guest's request for the second window: the first came whole */
    rhl_file(rhl.guest, ".part", part);
    T_EQ(stat(part, &st), 0); /* still open for the pieces to come, so its size on disk lags its buffer */
}

static void rhl_end(void) {
    PATHSTR path;
    CL_MapTransferReset();
    SV_StorageTransferReset();
    NET_SetPacketHook(NULL);
    test_client_stubs_set_fs_root(NULL);
    FOR_LOOP(i, 2) {
        rhl_file(i ? rhl.guest : rhl.host, "", path), remove(path);
        rhl_file(i ? rhl.guest : rhl.host, ".part", path), remove(path);
    }
    cls.state = ca_disconnected, cls.netchan.remote_address = (netadr_t){ .type = NA_LOOPBACK };
    memset(&sv, 0, sizeof(sv)), memset(&svs, 0, sizeof(svs));
}

/* The host is lost after a nonfinal piece: the guest's link drops (CL_Disconnect stops the transfer), the part goes
 * and its own recording stays LastReplay. 1.29.2's guest wrote its own LastReplay.w3g; this one keeps its own too. */
TEST(server_replay_host_lost, a_host_lost_mid_transfer_leaves_the_guests_own_replay) {
    PATHSTR part;
    struct stat st;
    uint32_t size, crc;
    rhl_begin(&size, &crc);
    rhl_first_window();
    rhl_guest_keeps_its_own(size, crc);
    rhl.count = 0;          /* the host is gone: nothing more comes from it */
    CL_MapTransferReset(); /* what CL_Disconnect does when the link drops */
    rhl_file(rhl.guest, ".part", part);
    T_NE(stat(part, &st), 0); /* no partial copy is left behind */
    rhl_guest_keeps_its_own(size, crc);
    rhl_end();
}

/* The transfer stalls: the host stays but sends nothing more. While the guest waits its own recording is its
 * LastReplay; when the pieces come again the host's whole copy replaces it. */
TEST(server_replay_host_lost, a_stalled_transfer_keeps_the_guests_replay_until_the_copy_is_whole) {
    PATHSTR path;
    uint32_t size, crc, got, gsize;
    uint32_t const host = rhl_begin(&size, &crc);
    rhl_first_window();
    CL_MapTransferFrame(); /* the score screen goes on; the guest has asked and waits */
    rhl_guest_keeps_its_own(size, crc);
    while (rhl_pump(RHL_SLOTS)) {}
    T_ASSERT(CL_ReceivedReplay());
    rhl_file(rhl.guest, "", path);
    rhl_crc(path, &gsize, &got);
    T_EQ(gsize, (uint32_t)RHL_SIZE);
    T_EQ(got, host);
    rhl_end();
}
