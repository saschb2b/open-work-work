#include "common/common.h"
#include "common/online_packet.h"
#include "shared/test.h"
#include <stdlib.h>

TEST(online_packet, reassembles_signon_and_maximum_engine_message) {
    uint32_t sizes[] = { 1, ONLINE_FRAGMENT_DATA, ONLINE_FRAGMENT_DATA + 1, 1400, MAX_MSGLEN };
    uint8_t *input = malloc(MAX_MSGLEN), *output = malloc(MAX_MSGLEN);
    T_NOT_NULL(input); T_NOT_NULL(output);
    if (!input || !output) { free(input); free(output); return; }
    for (uint32_t i = 0; i < MAX_MSGLEN; i++) input[i] = (uint8_t)(i * 73);
    FOR_LOOP(n, sizeof(sizes) / sizeof(sizes[0])) {
        onlineAssembly_t assembly = {0};
        sizeBuf_t message = { .data = output, .maxsize = MAX_MSGLEN };
        uint32_t offset = 0;
        while (offset < sizes[n]) {
            uint8_t fragment[ONLINE_FRAGMENT_SIZE];
            uint32_t size = Online_WriteFragment(fragment, n + 1, sizes[n], offset, input);
            T_ASSERT(size > ONLINE_FRAGMENT_HEADER && size <= ONLINE_FRAGMENT_SIZE);
            offset += size - ONLINE_FRAGMENT_HEADER;
            int result = Online_ReadFragment(&assembly, fragment, size, &message);
            T_EQ(result, offset == sizes[n] ? (int)sizes[n] : 0);
        }
        T_EQ(message.cursize, sizes[n]);
        T_EQ(message.readcount, 0);
        T_ASSERT(!memcmp(input, output, sizes[n])); T_NULL(assembly.data);
    }
    free(input); free(output);
}

TEST(online_packet, interleaved_peers_and_channels_keep_independent_packets) {
    uint8_t input[3][2400], output[3][2400], fragment[ONLINE_FRAGMENT_SIZE];
    onlineAssembly_t peers[3] = {{0}};
    sizeBuf_t messages[3] = {{0}};
    FOR_LOOP(i, 3) {
        memset(input[i], i + 1, sizeof(input[i]));
        messages[i].data = output[i]; messages[i].maxsize = sizeof(output[i]);
    }
    for (uint32_t offset = 0; offset < sizeof(input[0]); offset += ONLINE_FRAGMENT_DATA) FOR_LOOP(i, 3) {
        uint32_t size = Online_WriteFragment(fragment, 7, sizeof(input[i]), offset, input[i]);
        int result = Online_ReadFragment(&peers[i], fragment, size, &messages[i]);
        T_EQ(result, offset + ONLINE_FRAGMENT_DATA >= sizeof(input[i]) ? (int)sizeof(input[i]) : 0);
    }
    FOR_LOOP(i, 3) T_ASSERT(!memcmp(input[i], output[i], sizeof(input[i])));
}

TEST(online_packet, rejects_truncation_overflow_wrong_identity_and_out_of_order_data) {
    uint8_t input[3000] = {0}, output[3000], fragment[ONLINE_FRAGMENT_SIZE];
    onlineAssembly_t assembly = {0};
    sizeBuf_t message = { .data = output, .maxsize = sizeof(output) };
    uint32_t size = Online_WriteFragment(fragment, 1, sizeof(input), 0, input);
    T_EQ(Online_ReadFragment(&assembly, fragment, size - 1, &message), -1);
    T_NULL(assembly.data);
    T_EQ(Online_ReadFragment(&assembly, fragment, ONLINE_FRAGMENT_HEADER, &message), -1);
    size = Online_WriteFragment(fragment, 1, sizeof(input), ONLINE_FRAGMENT_DATA, input);
    T_EQ(Online_ReadFragment(&assembly, fragment, size, &message), -1);
    size = Online_WriteFragment(fragment, 1, sizeof(input), 0, input);
    T_EQ(Online_ReadFragment(&assembly, fragment, size, &message), 0);
    size = Online_WriteFragment(fragment, 2, sizeof(input), ONLINE_FRAGMENT_DATA, input);
    T_EQ(Online_ReadFragment(&assembly, fragment, size, &message), -1); T_NULL(assembly.data);
    size = Online_WriteFragment(fragment, 3, sizeof(input), 0, input);
    fragment[4] = fragment[5] = fragment[6] = fragment[7] = 255; /* untrusted total = UINT32_MAX */
    T_EQ(Online_ReadFragment(&assembly, fragment, size, &message), -1); T_NULL(assembly.data);
    size = Online_WriteFragment(fragment, 4, sizeof(input), 0, input);
    message.maxsize = 100;
    T_EQ(Online_ReadFragment(&assembly, fragment, size, &message), -1);
    T_EQ(message.cursize, 0);
}

TEST(online_packet, new_message_and_explicit_cleanup_discard_incomplete_message) {
    uint8_t input[1400] = {42}, output[1400], fragment[ONLINE_FRAGMENT_SIZE];
    onlineAssembly_t assembly = {0};
    sizeBuf_t message = { .data = output, .maxsize = sizeof(output) };
    uint32_t size = Online_WriteFragment(fragment, 8, sizeof(input), 0, input);
    T_EQ(Online_ReadFragment(&assembly, fragment, size, &message), 0);
    size = Online_WriteFragment(fragment, 9, 30, 0, input);
    T_EQ(Online_ReadFragment(&assembly, fragment, size, &message), 30);
    T_EQ(output[0], 42); T_NULL(assembly.data);
    size = Online_WriteFragment(fragment, 10, sizeof(input), 0, input);
    T_EQ(Online_ReadFragment(&assembly, fragment, size, &message), 0);
    Online_ClearAssembly(&assembly);
    T_NULL(assembly.data); T_EQ(assembly.used, 0);
    size = Online_WriteFragment(fragment, 10, sizeof(input), ONLINE_FRAGMENT_DATA, input);
    T_EQ(Online_ReadFragment(&assembly, fragment, size, &message), -1);
}

TEST(online_packet, compresses_large_and_single_fragment_payloads_and_reassembles_exact) {
    uint32_t const sizes[] = { 512, 100 * 1024 };
    uint8_t *input = malloc(100 * 1024), *output = malloc(100 * 1024);
    T_NOT_NULL(input); T_NOT_NULL(output);
    if (!input || !output) { free(input); free(output); return; }
    FOR_LOOP(i, 100 * 1024) input[i] = (uint8_t)((i % 32) < 28 ? 0 : (i / 32) & 0xff);
    FOR_LOOP(n, sizeof(sizes) / sizeof(sizes[0])) {
        uint8_t *compressed = NULL;
        uint32_t const size_word = Online_PreparePayload(input, sizes[n], &compressed);
        T_ASSERT((size_word & ONLINE_SIZE_COMPRESSED_BIT) != 0);
        T_NOT_NULL(compressed);
        uint32_t const wire_len = size_word & ONLINE_SIZE_MASK;
        T_ASSERT(wire_len > 0 && wire_len < sizes[n] / 4);
        onlineAssembly_t assembly = {0};
        sizeBuf_t message = { .data = output, .maxsize = sizes[n] };
        uint32_t offset = 0, fragments = 0;
        while (offset < wire_len) {
            uint8_t fragment[ONLINE_FRAGMENT_SIZE];
            uint32_t const frag_len = Online_WriteFragment(fragment, 20 + n, size_word, offset, compressed);
            T_ASSERT(frag_len > ONLINE_FRAGMENT_HEADER && frag_len <= ONLINE_FRAGMENT_SIZE);
            offset += frag_len - ONLINE_FRAGMENT_HEADER;
            fragments++;
            int const result = Online_ReadFragment(&assembly, fragment, frag_len, &message);
            T_EQ(result, offset == wire_len ? (int)sizes[n] : 0);
        }
        if (sizes[n] == 100 * 1024) T_ASSERT(fragments < 20);
        T_EQ(message.cursize, sizes[n]);
        T_EQ(message.readcount, 0);
        T_ASSERT(!memcmp(input, output, sizes[n]));
        T_NULL(assembly.data);
        free(compressed);
    }
    free(input); free(output);
}

TEST(online_packet, skips_compression_for_tiny_or_incompressible_payloads) {
    uint8_t tiny[NETCHAN_COMPRESS_MIN - 1] = {0};
    uint8_t *compressed = (uint8_t *)1;
    T_EQ(Online_PreparePayload(tiny, sizeof(tiny), &compressed), (uint32_t)sizeof(tiny));
    T_NULL(compressed);
    T_EQ(Online_PreparePayload(NULL, 128, &compressed), 0u); T_NULL(compressed);
    T_EQ(Online_PreparePayload(tiny, 0, &compressed), 0u); T_NULL(compressed);
    T_EQ(Online_PreparePayload(tiny, MAX_MSGLEN + 1, &compressed), 0u); T_NULL(compressed);
    uint8_t noise[2048], output[2048], fragment[ONLINE_FRAGMENT_SIZE];
    uint32_t state = 0x13579bdfu;
    FOR_LOOP(i, sizeof(noise)) { state = state * 1664525u + 1013904223u; noise[i] = (uint8_t)(state >> 24); }
    uint32_t const size_word = Online_PreparePayload(noise, sizeof(noise), &compressed);
    T_EQ(size_word, (uint32_t)sizeof(noise));
    T_NULL(compressed);
    onlineAssembly_t assembly = {0};
    sizeBuf_t message = { .data = output, .maxsize = sizeof(output) };
    for (uint32_t offset = 0; offset < sizeof(noise);) {
        uint32_t const frag_len = Online_WriteFragment(fragment, 30, size_word, offset, noise);
        offset += frag_len - ONLINE_FRAGMENT_HEADER;
        int const result = Online_ReadFragment(&assembly, fragment, frag_len, &message);
        T_EQ(result, offset == sizeof(noise) ? (int)sizeof(noise) : 0);
    }
    T_ASSERT(!memcmp(noise, output, sizeof(noise)));
}

TEST(online_packet, rejects_corrupt_mismatched_empty_and_oversized_compressed_packets) {
    uint8_t output[2048], fragment[ONLINE_FRAGMENT_SIZE];
    onlineAssembly_t assembly = {0};
    sizeBuf_t message = { .data = output, .maxsize = sizeof(output) };
    /* Corrupt raw deflate bytes. */
    uint8_t const garbage[64] = { 0xff, 0xff, 0xff, 0xff, 0xaa, 0x55 };
    uint32_t len = Online_WriteFragment(fragment, 40, sizeof(garbage) | ONLINE_SIZE_COMPRESSED_BIT, 0, garbage);
    T_EQ(Online_ReadFragment(&assembly, fragment, len, &message), -1); T_NULL(assembly.data);
    /* Valid raw-deflate empty stream (inflates to 0 bytes) is rejected. */
    uint8_t const empty_deflate[2] = { 0x03, 0x00 };
    len = Online_WriteFragment(fragment, 41, sizeof(empty_deflate) | ONLINE_SIZE_COMPRESSED_BIT, 0, empty_deflate);
    T_EQ(Online_ReadFragment(&assembly, fragment, len, &message), -1); T_NULL(assembly.data);
    /* Zero wire length with compression flag set. */
    T_EQ(Online_WriteFragment(fragment, 42, ONLINE_SIZE_COMPRESSED_BIT, 0, garbage), 0u);
    /* Mismatched ONLINE_SIZE_COMPRESSED_BIT across fragments of the same message. */
    uint8_t two_frags[ONLINE_FRAGMENT_DATA + 64] = {0};
    len = Online_WriteFragment(fragment, 43, sizeof(two_frags) | ONLINE_SIZE_COMPRESSED_BIT, 0, two_frags);
    T_EQ(Online_ReadFragment(&assembly, fragment, len, &message), 0);
    len = Online_WriteFragment(fragment, 43, sizeof(two_frags), ONLINE_FRAGMENT_DATA, two_frags);
    T_EQ(Online_ReadFragment(&assembly, fragment, len, &message), -1); T_NULL(assembly.data);
    /* Decompression bomb exceeding message->maxsize (wire length fits, inflated length overflows). */
    uint8_t bomb[4096] = {0}, *compressed = NULL;
    uint32_t const size_word = Online_PreparePayload(bomb, sizeof(bomb), &compressed);
    T_ASSERT((size_word & ONLINE_SIZE_COMPRESSED_BIT) != 0);
    T_ASSERT((size_word & ONLINE_SIZE_MASK) < sizeof(output));
    len = Online_WriteFragment(fragment, 44, size_word, 0, compressed);
    T_EQ(Online_ReadFragment(&assembly, fragment, len, &message), -1); T_NULL(assembly.data);
    free(compressed);
}
