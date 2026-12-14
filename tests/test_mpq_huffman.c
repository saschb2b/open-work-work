/*
 * test_mpq_huffman.c - Blizzard's adaptive Huffman stage of WAVE sectors (common/mpq.c, Mpq_HuffDecode). The decoder
 * looks up MPQ_HUFF_PEEK_BITS bits at a time in a table it refills whenever an escape inserts a new symbol, and walks
 * bit by bit near the stream's end. Random profile-7 streams hit every case: short and long codes, escapes that
 * change the tree mid-stream, the end marker, and an output cap reached on any byte. Each stream is decoded at many
 * output sizes and the results are folded into one CRC, taken from the bit-by-bit decoder the table replaced.
 */
#include "common/mpq.h"
#include "shared/test.h"
#include <zlib.h>

#define MH_STREAMS 8           // random sectors; half mono, half stereo ADPCM after the Huffman stage
#define MH_INPUT 601           // bytes; one sector's compressed payload, odd so no cap equals it (that is a stored sector)
#define MH_MAX_CAP 4096        // bytes; one sector's decoded size at the writer's 4 KiB sectors
#define MH_GOLDEN 0xaf5e45afu  // CRC-32 of every (ok, size, bytes) result, from the decoder before the lookup table

TEST(mpq_huffman, wave_sectors_decode_as_the_bit_by_bit_walk_did) {
    static uint8_t src[MH_INPUT], dst[MH_MAX_CAP];
    uint32_t seed = 2463534242u;
    uLong crc = crc32(0, NULL, 0);
    FOR_LOOP(stream, MH_STREAMS) {
        src[0] = stream & 1 ? 0x81 : 0x41, src[1] = 7; /* Huffman over stereo or mono ADPCM; profile 7 */
        for (uint32_t i = 2; i < MH_INPUT; i++)
            seed ^= seed << 13, seed ^= seed >> 17, seed ^= seed << 5, src[i] = (uint8_t)seed;
        for (uint32_t cap = 4; cap <= MH_MAX_CAP; cap += cap < 256 ? 1 : 37) {
            uint32_t size = 0;
            uint8_t const ok = Mpq_TestDecompressSector(src, MH_INPUT, dst, cap, &size);
            crc = crc32(crc, &ok, 1);
            if (ok) crc = crc32(crc, (uint8_t const *)&size, sizeof(size)), crc = crc32(crc, dst, size);
        }
    }
    T_EQ((uint32_t)crc, MH_GOLDEN);
}
