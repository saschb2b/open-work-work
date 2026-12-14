/* test_server_net_traffic.c — server-side LAN traffic optimizations (protocol 38):
 * compressed fragmented netchan packets, PF_Unicast coalescing in SV_Frame/SV_Begin_f,
 * dense signon baseline packing, and off-screen static-scenery animation frame freeze. */
#include <stdlib.h>
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "../../../common/net.h"
#include "server/server.h"

void test_client_stubs_clear_cvars(void);
void SV_EmitPacketEntities(clientFrame_t const *from, clientFrame_t const *to, sizeBuf_t *msg);

static struct {
    uint32_t count, total_bytes, max_size;
    uint32_t size[64];
    uint8_t data[64][NETCHAN_DATAGRAM_SIZE];
} snt_wire;

static void snt_hook(NETSOURCE netsrc, int length, void const *data, netadr_t to) {
    (void)netsrc; (void)to;
    snt_wire.total_bytes += (uint32_t)length;
    if ((uint32_t)length > snt_wire.max_size) snt_wire.max_size = (uint32_t)length;
    if (snt_wire.count < 64 && (uint32_t)length <= NETCHAN_DATAGRAM_SIZE) {
        memcpy(snt_wire.data[snt_wire.count], data, (size_t)length);
        snt_wire.size[snt_wire.count] = (uint32_t)length;
    }
    snt_wire.count++;
}

/* One spawned client over a 64-edict world; shared with test_server_scenery_frame.c. */
edict_t snt_edicts[64];
gameClient_t snt_player;
static struct game_export snt_ge;
static uint32_t snt_unicasts_to_emit;

static void snt_customize(uint32_t player, edict_t const *ent, entityState_t *state) { (void)player; (void)ent; (void)state; }
static uint32_t snt_datagram(edict_t *ent, uint8_t *data, uint32_t size) {
    (void)ent;
    if (size < 2) return 0;
    data[0] = data[1] = 0;
    return 2;
}
static edict_t *snt_client_ent(uint32_t playernum) { (void)playernum; return &snt_edicts[0]; }
static cstring_t snt_theme(cstring_t s) { return s; }
static void snt_write_state(edict_t *ent) { (void)ent; } /* a replay STATE holds no state of the test game's own */

static void snt_emit_unicasts(edict_t *clent) {
    FOR_LOOP(i, snt_unicasts_to_emit) {
        MSG_WriteByte(&sv.multicast, svc_ui_entity_stats);
        MSG_WriteByte(&sv.multicast, 0);
        MSG_WriteByte(&sv.multicast, 0);
        PF_Unicast(clent);
    }
}

static void snt_run_frame(void) { snt_emit_unicasts(&snt_edicts[0]); }
static void snt_client_begin(edict_t *ent) { snt_emit_unicasts(ent); }

void snt_setup(uint32_t num_edicts) {
    test_client_stubs_clear_cvars();
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    memset(snt_edicts, 0, sizeof(snt_edicts));
    memset(&snt_player, 0, sizeof(snt_player));
    memset(&snt_ge, 0, sizeof(snt_ge));
    memset(&snt_wire, 0, sizeof(snt_wire));
    SZ_Init(&sv.multicast, sv.multicast_buf, sizeof(sv.multicast_buf));
    svs.initialized = true;
    sv.state = ss_game;
    sv.loading_released = true;
    svs.num_clients = 1;
    svs.num_client_entities = MAX_PACKET_ENTITIES * 4;
    svs.client_entities = MemAlloc(sizeof(entityState_t) * svs.num_client_entities);
    snt_ge.max_clients = 1; snt_ge.max_edicts = 64; snt_ge.edict_size = sizeof(edict_t);
    snt_ge.edicts = snt_edicts; snt_ge.num_edicts = num_edicts;
    snt_ge.RunFrame = snt_run_frame; snt_ge.ClientBegin = snt_client_begin;
    snt_ge.ClientEntity = snt_client_ent; snt_ge.CustomizeEntity = snt_customize;
    snt_ge.WriteClientDatagram = snt_datagram; snt_ge.GetThemeValue = snt_theme;
    snt_ge.WritePlayerState = snt_write_state;
    ge = &snt_ge;
    client_t *cl = &svs.clients[0];
    cl->state = cs_spawned;
    cl->lastframe = (uint32_t)-1;
    cl->edict = &snt_edicts[0];
    cl->edict->client = &snt_player;
    cl->edict->inuse = true;
    cl->netchan.remote_address = (netadr_t){ .type = NA_IP, .ip = { 127, 0, 0, 1 }, .port = 28200 };
    SZ_Init(&cl->netchan.message, cl->netchan.message_buf, MAX_MSGLEN);
}

void snt_teardown(void) {
    NET_SetPacketHook(NULL);
    SAFE_DELETE(svs.client_entities, MemFree);
    SAFE_DELETE(sv.baselines, MemFree);
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
}

/* A compressible 100 KB snapshot compresses before fragmentation, taking far fewer UDP datagrams than 74 and
 * reassembling + inflating byte-exact on the receiver. */
TEST(netchan, compressed_large_packet_uses_fewer_fragments_and_reassembles_exact) {
    enum { SIZE = 100 * 1024 };
    struct netchan *tx = calloc(1, sizeof(*tx)), *rx = calloc(1, sizeof(*rx));
    uint8_t *expected = malloc(SIZE);
    static uint8_t buf[MAX_MSGLEN];
    uint32_t completed = 0;

    T_NOT_NULL(tx); T_NOT_NULL(rx); T_NOT_NULL(expected);
    if (!tx || !rx || !expected) { free(tx); free(rx); free(expected); return; }
    tx->remote_address = (netadr_t){ .type = NA_IP, .ip = { 127, 0, 0, 1 }, .port = 28201 };
    SZ_Init(&tx->message, tx->message_buf, MAX_MSGLEN);
    /* Realistic snapshot-like structure: repeated entity records with incremental IDs and +100 frame deltas. */
    FOR_LOOP(i, SIZE) expected[i] = (uint8_t)((i % 32) < 20 ? 0 : ((i / 32) + i) & 0x3f);
    SZ_Write(&tx->message, expected, SIZE);
    memset(&snt_wire, 0, sizeof(snt_wire));
    NET_SetPacketHook(snt_hook);
    Netchan_Transmit(NS_SERVER, tx);
    NET_SetPacketHook(NULL);
    T_ASSERT(snt_wire.count > 1 && snt_wire.count < 25); /* uncompressed 100 KB takes 74 fragments */
    T_ASSERT(snt_wire.total_bytes < SIZE / 3);
    FOR_LOOP(i, snt_wire.count) {
        memcpy(buf, snt_wire.data[i], snt_wire.size[i]);
        sizeBuf_t msg = { .data = buf, .maxsize = sizeof(buf), .cursize = snt_wire.size[i] };
        if (!Netchan_Process(rx, &msg)) continue;
        completed++;
        T_EQ(msg.cursize - msg.readcount, SIZE);
        T_EQ(memcmp(msg.data + msg.readcount, expected, SIZE), 0);
    }
    T_EQ(completed, 1u);
    free(tx); free(rx); free(expected);
}

/* Multiple PF_Unicast calls during a server simulation tick coalesce with svc_frame into one UDP packet;
 * standalone PF_Unicast calls outside a frame still flush immediately; SV_Begin_f coalesces ClientBegin unicasts. */
TEST(server_net, unicast_coalesces_during_frame_and_begin) {
    struct game_export *saved_ge = ge;
    snt_setup(2);
    NET_SetPacketHook(snt_hook);

    /* Inside SV_Frame: 6 unicasts + svc_frame travel in one coalesced packet. */
    snt_unicasts_to_emit = 6;
    sv.next_frame_msec = 0;
    SV_Frame(FRAMETIME);
    T_EQ(snt_wire.count, 1u);

    /* Outside SV_Frame: standalone PF_Unicast transmits immediately. */
    memset(&snt_wire, 0, sizeof(snt_wire));
    MSG_WriteByte(&sv.multicast, svc_nop);
    PF_Unicast(&snt_edicts[0]);
    T_EQ(snt_wire.count, 1u);

    /* Inside SV_Begin_f: 20 ClientBegin unicasts coalesce into one packet. */
    memset(&snt_wire, 0, sizeof(snt_wire));
    svs.clients[0].state = cs_connected;
    snt_unicasts_to_emit = 20;
    uint8_t cmd_buf[16];
    sizeBuf_t cmd = { .data = cmd_buf, .maxsize = sizeof(cmd_buf) };
    MSG_WriteString(&cmd, "begin");
    SV_ExecuteUserCommand(&cmd, &svs.clients[0]);
    T_EQ(snt_wire.count, 1u);

    snt_teardown();
    ge = saved_ge;
}

/* Static scenery outside the camera view freezes state->frame to 0 in snapshots so off-screen trees emit zero
 * per-tick frame deltas; on-screen scenery keeps its live frame, and panning near off-screen scenery restores it. */
TEST(server_net, offscreen_static_scenery_freezes_animation_frame) {
    struct game_export *saved_ge = ge;
    uint8_t delta_buf[1024];
    sizeBuf_t msg;

    snt_setup(3);
    snt_player.ps.vieworigin = (vec3_t){ 0.0f, 0.0f, 0.0f };
    snt_edicts[1] = (edict_t){ .inuse = true, .svflags = SVF_STATIC_SCENERY,
                               .s = { .number = 1, .model = 1, .origin = { 100.0f, 100.0f, 0.0f }, .frame = 500 } };
    snt_edicts[2] = (edict_t){ .inuse = true, .svflags = SVF_STATIC_SCENERY,
                               .s = { .number = 2, .model = 1, .origin = { 6000.0f, 6000.0f, 0.0f }, .frame = 700 } };

    /* Frame 1: entity 1 is on-screen (frame 500), entity 2 is off-screen and new to the client (its frame, 700). */
    SV_BuildClientFrame(&svs.clients[0]);
    clientFrame_t const *f1 = &svs.clients[0].frames[0];
    T_EQ(f1->num_entities, 2u);
    T_EQ(svs.client_entities[f1->first_entity + 0].frame, 500u);
    T_EQ(svs.client_entities[f1->first_entity + 1].frame, 700u);

    /* Advance both entities' animation clocks: only on-screen entity 1 emits a delta; off-screen entity 2 emits 0 bytes. */
    snt_edicts[1].s.frame = 600;
    snt_edicts[2].s.frame = 800;
    SV_BuildClientFrame(&svs.clients[0]);
    clientFrame_t const *f2 = &svs.clients[0].frames[1];
    SZ_Init(&msg, delta_buf, sizeof(delta_buf));
    SV_EmitPacketEntities(f1, f2, &msg);
    msg.readcount = 0;
    T_EQ(MSG_ReadByte(&msg), svc_packetentities);
    uint32_t bits = 0;
    int const first_num = MSG_ReadEntityBits(&msg, &bits);
    T_EQ(first_num, 1);
    entityState_t decoded = { .frame = 500 };
    MSG_ReadDeltaEntity(&msg, &decoded, first_num, bits);
    T_EQ(decoded.frame, 600u);
    T_EQ(MSG_ReadEntityBits(&msg, &bits), 0); /* entity 2 produced no delta */

    /* Pan camera to entity 2: its live animation frame (800) immediately resumes. */
    snt_player.ps.vieworigin = (vec3_t){ 6000.0f, 6000.0f, 0.0f };
    SV_BuildClientFrame(&svs.clients[0]);
    clientFrame_t const *f3 = &svs.clients[0].frames[2];
    T_EQ(svs.client_entities[f3->first_entity + 0].frame, 600u); /* entity 1 now off-screen: its last frame shown */
    T_EQ(svs.client_entities[f3->first_entity + 1].frame, 800u); /* entity 2 now on-screen */

    snt_teardown();
    ge = saved_ge;
}

/* Signon baselines pack densely within BZ_SIGNON_SIZE (without the old 512-byte reserve) and compress on the wire. */
TEST(server_net, baselines_pack_densely_and_compress_within_signon_budget) {
    struct game_export *saved_ge = ge;
    char next[32] = "baselines";
    uint32_t pages = 0;

    snt_setup(48);
    svs.clients[0].state = cs_connected;
    sv.baselines = MemAlloc(sizeof(entityState_t) * 64);
    FOR_LOOP(i, 48) {
        snt_edicts[i].inuse = true;
        sv.baselines[i] = (entityState_t){ .number = i, .class_id = MAKEFOURCC('L','T','l','t'), .model = 12,
                                           .origin = { 100.0f + i * 32.0f, -200.0f, 0.0f }, .scale = 1.0f };
    }
    NET_SetPacketHook(snt_hook);
    struct netchan *rx = calloc(1, sizeof(*rx));
    static uint8_t pkt[MAX_MSGLEN];
    T_NOT_NULL(rx);
    while (rx && strcmp(next, "precache") && pages < 20) {
        uint8_t cmd_buf[32];
        sizeBuf_t cmd = { .data = cmd_buf, .maxsize = sizeof(cmd_buf) };
        MSG_WriteString(&cmd, next);
        memset(&snt_wire, 0, sizeof(snt_wire));
        SV_ExecuteUserCommand(&cmd, &svs.clients[0]);
        T_EQ(snt_wire.count, 1u); /* never fragments */
        T_ASSERT(snt_wire.max_size <= BZ_SIGNON_SIZE);
        memcpy(pkt, snt_wire.data[0], snt_wire.size[0]);
        sizeBuf_t msg = { .data = pkt, .maxsize = sizeof(pkt), .cursize = snt_wire.size[0] };
        T_ASSERT(Netchan_Process(rx, &msg));
        next[0] = 0;
        while (msg.readcount < msg.cursize) {
            int const op = MSG_ReadByte(&msg);
            if (op == svc_spawnbaseline) {
                uint32_t bits; entityState_t ent = { 0 };
                int const num = MSG_ReadEntityBits(&msg, &bits);
                MSG_ReadDeltaEntity(&msg, &ent, num, bits);
            } else {
                T_EQ(op, svc_mirror);
                MSG_ReadStringN(&msg, next, sizeof(next));
            }
        }
        pages++;
    }
    T_STREQ(next, "precache");
    T_ASSERT(pages <= 2u); /* 48 * ~28B = ~1344B fits in 2 dense pages instead of 3+ with the old 512B margin */
    free(rx);
    snt_teardown();
    ge = saved_ge;
}
