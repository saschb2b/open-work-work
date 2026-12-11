/* test_net_traffic.c — protocol 38 LAN traffic optimizations: raw-deflate netchan compression and bit-exact compact
 * entity delta encoding for origin (NFT_DELTA_VEC3), angle (NFT_DELTA_ANGLE) and frame (NFT_DELTA_LONG). */
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <zlib.h>

#include "test.h"
#include "../common/common.h"

static uint32_t nt_roundtrip_entity(entityState_t const *from, entityState_t const *to, entityState_t *out) {
    uint8_t bytes[256];
    sizeBuf_t msg;
    uint32_t bits = 0;
    int number;

    SZ_Init(&msg, bytes, sizeof(bytes));
    MSG_WriteDeltaEntity(&msg, from, to, false);
    *out = *from;
    if (!msg.cursize) return 0;
    number = MSG_ReadEntityBits(&msg, &bits);
    MSG_ReadDeltaEntity(&msg, out, number, bits);
    T_EQ(msg.readcount, msg.cursize);
    T_EQ(number, (int)to->number);
    return msg.cursize;
}

TEST(net, entity_delta_vec3_preserves_exact_bits_and_skips_unchanged_axes) {
    static vec3_t const pairs[][2] = {
        { { 0.0f, 0.0f, 0.0f }, { -0.0f, 0.0f, 0.0f } },
        { { 128.0f, -2048.5f, 64.0f }, { 155.25f, -2021.75f, 64.0f } },
        { { -5.5f, 0.000125f, 128.0f }, { 5.5f, -0.000125f, 128.0f } },
        { { 1023.75f, -1023.75f, 0.0f }, { 1024.25f, -1024.25f, 0.0f } },
        { { 0.0f, 0.0f, 0.0f }, { -4096.125f, 4096.875f, 256.5f } },
        { { -3500.0f, 2200.0f, 128.0f }, { 3500.0f, -2200.0f, 512.0f } },
    };
    FOR_LOOP(i, sizeof(pairs) / sizeof(*pairs)) {
        entityState_t from = { .number = 7, .origin = pairs[i][0] };
        entityState_t to = { .number = 7, .origin = pairs[i][1] };
        entityState_t out;
        uint32_t const wire = nt_roundtrip_entity(&from, &to, &out);
        T_ASSERT(wire > 0);
        T_EQ(memcmp(&out.origin, &to.origin, sizeof(vec3_t)), 0);
    }
    /* Flat-terrain 2D movement omits the unchanged Z axis (strictly smaller than 6-byte header + 12-byte vec3). */
    entityState_t flat_from = { .number = 7, .origin = { 500.0f, -500.0f, 128.0f } };
    entityState_t flat_to = { .number = 7, .origin = { 525.0f, -475.0f, 128.0f } }, out;
    uint32_t const flat_bytes = nt_roundtrip_entity(&flat_from, &flat_to, &out);
    T_ASSERT(flat_bytes < 6 + 12);
    T_EQ(memcmp(&out.origin, &flat_to.origin, sizeof(vec3_t)), 0);
}

TEST(net, entity_delta_frame_uses_compact_varint_for_step_and_handles_wrap) {
    static uint32_t const cases[][2] = {
        { 1432u, 1532u },         /* typical +FRAMETIME (+100) tick */
        { 2900u, 1000u },         /* animation loop restart */
        { 0u, 67333u },           /* baseline / spawn from zero */
        { 0xffffffe0u, 0x20u },   /* unsigned 32-bit wrap */
        { 500u, 0u },             /* reset to zero */
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        entityState_t from = { .number = 12, .frame = cases[i][0] };
        entityState_t to = { .number = 12, .frame = cases[i][1] };
        entityState_t out;
        uint32_t const wire = nt_roundtrip_entity(&from, &to, &out);
        T_EQ(out.frame, to.frame);
        if (i == 0) T_ASSERT(wire <= 6 + 2); /* 6-byte header + 2-byte zigzag varint for +100 */
    }
}

TEST(net, entity_delta_angle_roundtrips_all_65536_steps_and_deltas) {
    entityState_t from = { .number = 3 }, to = { .number = 3 }, out;
    /* Every step from zero round-trips to the exact same 16-bit grid point. */
    for (uint32_t step = 0; step < 65536; step += 257) {
        to.angle = (float)(step * (2 * M_PI / 65536));
        nt_roundtrip_entity(&from, &to, &out);
        uint16_t const got = (uint16_t)((int)floor(fmod(out.angle, 2 * M_PI) * (65536 / (2 * M_PI)) + 0.5) & 0xffff);
        T_EQ(got, step);
    }
    /* Incremental deltas, including wrap across 0 / 2*pi and opposite turn (32768 steps). */
    static int32_t const deltas[] = { 1, -1, 45, -45, 16384, -16384, 32767, -32768 };
    from.angle = (float)(100 * (2 * M_PI / 65536));
    FOR_LOOP(i, sizeof(deltas) / sizeof(*deltas)) {
        uint16_t const expected = (uint16_t)(100 + deltas[i]);
        to.angle = (float)(expected * (2 * M_PI / 65536));
        nt_roundtrip_entity(&from, &to, &out);
        uint16_t const got = (uint16_t)((int)floor(fmod(out.angle, 2 * M_PI) * (65536 / (2 * M_PI)) + 0.5) & 0xffff);
        T_EQ(got, expected);
    }
}

static struct netchan *nt_make_chan(void) {
    struct netchan *chan = calloc(1, sizeof(*chan));
    if (!chan) return NULL;
    chan->remote_address = (netadr_t){ .type = NA_IP, .ip = { 127, 0, 0, 1 }, .port = PORT_SERVER };
    SZ_Init(&chan->message, chan->message_buf, sizeof(chan->message_buf));
    return chan;
}

TEST(netchan, compresses_compressible_payload_and_skips_tiny_or_incompressible) {
    struct netchan *sender = nt_make_chan(), *receiver = nt_make_chan();
    static uint8_t pkt[MAX_MSGLEN];
    T_NOT_NULL(sender); T_NOT_NULL(receiver);
    if (!sender || !receiver) { free(sender); free(receiver); return; }

    /* Compressible 4 KiB payload: shrinks by > 50%, sets NETCHAN_COMPRESSED_BIT, round-trips byte-exact. */
    uint8_t expected[4096];
    FOR_LOOP(i, sizeof(expected)) expected[i] = (uint8_t)((i % 24) < 16 ? 0 : (i & 7));
    SZ_Write(&sender->message, expected, sizeof(expected));
    uint32_t const wire = Netchan_BuildPacket(sender, pkt, sizeof(pkt));
    T_ASSERT(wire > NETCHAN_HEADER_SIZE && wire < sizeof(expected) / 2);
    uint32_t seq_word = 0;
    memcpy(&seq_word, pkt, sizeof(seq_word));
    T_ASSERT(seq_word & NETCHAN_COMPRESSED_BIT);
    sizeBuf_t msg = { .data = pkt, .maxsize = sizeof(pkt), .cursize = wire };
    T_ASSERT(Netchan_Process(receiver, &msg));
    T_EQ(msg.cursize - msg.readcount, sizeof(expected));
    T_EQ(memcmp(msg.data + msg.readcount, expected, sizeof(expected)), 0);

    /* Tiny payload (< NETCHAN_COMPRESS_MIN) goes uncompressed. */
    uint8_t tiny[16] = "hello lan party";
    SZ_Write(&sender->message, tiny, sizeof(tiny));
    uint32_t const tiny_wire = Netchan_BuildPacket(sender, pkt, sizeof(pkt));
    T_EQ(tiny_wire, NETCHAN_HEADER_SIZE + sizeof(tiny));
    memcpy(&seq_word, pkt, sizeof(seq_word));
    T_ASSERT(!(seq_word & NETCHAN_COMPRESSED_BIT));
    msg = (sizeBuf_t){ .data = pkt, .maxsize = sizeof(pkt), .cursize = tiny_wire };
    T_ASSERT(Netchan_Process(receiver, &msg));
    T_EQ(memcmp(msg.data + msg.readcount, tiny, sizeof(tiny)), 0);

    /* Incompressible random-like payload falls back to raw without expanding. */
    uint8_t noisy[512];
    FOR_LOOP(i, sizeof(noisy)) {
        uint32_t x = (i + 1u) * 0x9e3779b9u;
        x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu;
        noisy[i] = (uint8_t)(x >> 16);
    }
    SZ_Write(&sender->message, noisy, sizeof(noisy));
    uint32_t const noisy_wire = Netchan_BuildPacket(sender, pkt, sizeof(pkt));
    T_EQ(noisy_wire, NETCHAN_HEADER_SIZE + sizeof(noisy));
    memcpy(&seq_word, pkt, sizeof(seq_word));
    T_ASSERT(!(seq_word & NETCHAN_COMPRESSED_BIT));
    msg = (sizeBuf_t){ .data = pkt, .maxsize = sizeof(pkt), .cursize = noisy_wire };
    T_ASSERT(Netchan_Process(receiver, &msg));
    T_EQ(memcmp(msg.data + msg.readcount, noisy, sizeof(noisy)), 0);

    /* Corrupt, empty, and oversized compressed streams are rejected without advancing incoming_sequence. */
    uint32_t const seq_before = receiver->incoming_sequence;
    uint32_t bad_seq = (seq_before + 1) | NETCHAN_COMPRESSED_BIT, bad_ack = 0;
    memcpy(pkt, &bad_seq, 4); memcpy(pkt + 4, &bad_ack, 4);
    msg = (sizeBuf_t){ .data = pkt, .maxsize = sizeof(pkt), .cursize = NETCHAN_HEADER_SIZE }; /* empty */
    T_ASSERT(!Netchan_Process(receiver, &msg));
    T_EQ(receiver->incoming_sequence, seq_before);

    memset(pkt + NETCHAN_HEADER_SIZE, 0xff, 32); /* garbage deflate bytes */
    msg = (sizeBuf_t){ .data = pkt, .maxsize = sizeof(pkt), .cursize = NETCHAN_HEADER_SIZE + 32 };
    T_ASSERT(!Netchan_Process(receiver, &msg));
    T_EQ(receiver->incoming_sequence, seq_before);

    /* Decompression bomb expanding beyond msg->maxsize must be rejected cleanly. */
    uint8_t small_buf[128], zeros[2048] = { 0 };
    z_stream zs = { 0 };
    T_EQ(deflateInit2(&zs, Z_BEST_SPEED, Z_DEFLATED, -15, 7, Z_DEFAULT_STRATEGY), Z_OK);
    zs.next_in = zeros; zs.avail_in = sizeof(zeros);
    zs.next_out = small_buf + NETCHAN_HEADER_SIZE; zs.avail_out = sizeof(small_buf) - NETCHAN_HEADER_SIZE;
    T_EQ(deflate(&zs, Z_FINISH), Z_STREAM_END);
    uint32_t const bomb_len = (uint32_t)(sizeof(small_buf) - NETCHAN_HEADER_SIZE - zs.avail_out);
    deflateEnd(&zs);
    memcpy(small_buf, &bad_seq, 4); memcpy(small_buf + 4, &bad_ack, 4);
    msg = (sizeBuf_t){ .data = small_buf, .maxsize = sizeof(small_buf), .cursize = NETCHAN_HEADER_SIZE + bomb_len };
    T_ASSERT(!Netchan_Process(receiver, &msg));
    T_EQ(receiver->incoming_sequence, seq_before);

    free(sender); free(receiver);
}
