#ifdef BZ_TESTS
/*
 * t_save_bytes.c - a save's long records go into the file without their zeros and come back as they were
 * (session/save_bytes.c, #2968). As they lie in memory, a game on Lost Temple was 42 MB, nine tenths of it zeros.
 */
#include "t_utils.h"
#include "../session/save_bytes.h"

#define SVY_BLOCK 65536 // bytes of a record that are coded together
#define SVY_ROOM (3 * SVY_BLOCK + 3391) // bytes; the longest record here, whose last block ends on no whole word

static uint8_t svy_in[SVY_ROOM + 2], svy_out[SVY_ROOM + 2]; /* a byte before the record and one after it */

/* Words of which one in `every` is not zero, or all are zero with 0; the same ones for every run. */
static void svy_fill(uint32_t every) {
    uint32_t seed = 1;
    memset(svy_in, 0, sizeof(svy_in));
    for (size_t i = 0; every && i + sizeof(uint32_t) <= sizeof(svy_in); i += sizeof(uint32_t)) {
        seed = seed * 1103515245u + 12345u;
        uint32_t const word = (seed >> 16) % every ? 0 : seed | 1;
        memcpy(svy_in + i, &word, sizeof(word));
    }
}

/* Writes and reads the record of that size that begins at `offset`; returns the bytes it took in the file. */
static long svy_trip(size_t size, size_t offset) {
    FILE *f = tmpfile();
    long taken;
    T_NOT_NULL(f);
    if (!f) return -1;
    memset(svy_out, 0xA5, sizeof(svy_out));
    T_ASSERT(SaveBytes(f, svy_in + offset, size));
    taken = ftell(f);
    rewind(f);
    T_ASSERT(LoadBytes(f, svy_out + offset, size));
    T_EQ(ftell(f), taken);
    T_ASSERT(!memcmp(svy_in + offset, svy_out + offset, size));
    T_EQ(svy_out[offset + size], 0xA5);
    T_ASSERT(!offset || svy_out[offset - 1] == 0xA5);
    fclose(f);
    return taken;
}

TEST(wc3_save, a_record_comes_back_as_it_was) {
    static uint32_t const every[] = { 0, 1, 2, 3, 100 };
    static size_t const sizes[] = { 1, 63, 64, 65, 66, 67, 68, 4096, SVY_BLOCK - 1, SVY_BLOCK, SVY_BLOCK + 1, SVY_ROOM };
    FOR_LOOP(i, sizeof(every) / sizeof(*every)) {
        svy_fill(every[i]);
        FOR_LOOP(j, sizeof(sizes) / sizeof(*sizes)) {
            /* the size of each block, a run's head at its start, and one for its last word */
            long const most = (long)(sizes[j] + (sizes[j] / SVY_BLOCK + 1) * 3 * sizeof(uint32_t));
            FOR_LOOP(offset, 2) T_ASSERT(svy_trip(sizes[j], offset) <= most);
        }
    }
}

TEST(wc3_save, zeros_take_no_room) {
    svy_fill(0);
    T_EQ(svy_trip(63, 0), 63);
    T_EQ(svy_trip(64, 0), 8);
    T_EQ(svy_trip(SVY_BLOCK, 0), 8);
    T_EQ(svy_trip(SVY_ROOM, 0), 3 * 8 + 8 + 3); /* the last three bytes are no word */
    svy_in[100] = 1;
    T_EQ(svy_trip(SVY_BLOCK, 0), 8 + 4 + 4); /* the word and the head of the zeros after it */
}

/* A changed file is refused by its checksum; what passes that still never writes past the record it is read into. */
TEST(wc3_save, runs_that_do_not_fit_are_refused) {
    static struct { uint32_t size; uint16_t zeros, words; bool cut; } const bad[] = {
        { 4, 16, 0 },              /* the good one: 64 zeros */
        { 4, 15, 0 },              /* a word short */
        { 4, 17, 0 },              /* a word too many */
        { 4, 65535, 0 },
        { 4, 15, 1 },              /* the word itself is not there */
        { 0, 0, 0 },
        { 5, 16, 0 },              /* a byte after the last word, which this record does not have */
        { 0x7ffffffc, 16, 0 },     /* more than any block */
        { 4, 16, 0, .cut = true }, /* the file ends inside it */
    };
    FOR_LOOP(i, sizeof(bad) / sizeof(*bad)) {
        FILE *f = tmpfile();
        T_NOT_NULL(f);
        if (!f) return;
        uint16_t const run[2] = { bad[i].zeros, bad[i].words };
        fwrite(&bad[i].size, sizeof(bad[i].size), 1, f), fwrite(run, bad[i].cut ? 2 : 4, 1, f);
        if (!bad[i].cut) fputc(1, f);
        rewind(f);
        memset(svy_out, 0xA5, sizeof(svy_out));
        T_EQ(LoadBytes(f, svy_out, 64), i == 0);
        T_EQ(svy_out[64], 0xA5);
        fclose(f);
    }
}
#endif
