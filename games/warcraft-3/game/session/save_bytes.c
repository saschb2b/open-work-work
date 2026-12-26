/* session/save_bytes.c - the bytes of a save file (docs/games/warcraft-3/automatic-saves.md#what-a-save-costs).
 *
 * Nine tenths of what a game writes down is zero: every entity, player and event has room for what most of them never
 * use. As it lies in memory that was 42 MB for a game on Lost Temple, and putting those on the disk and reading them
 * back for the checksum was most of the time the game stood still. So a long record goes in as runs: how many words are
 * zero, how many follow as they are, and those. */
#include "g_local.h"
#include "session/save_bytes.h"

#define SAVE_BLOCK_WORDS 16384 // words of a record coded at a time, 64 KB; a run's two counts of 16 bits hold them
#define SAVE_BLOCK_BYTES (SAVE_BLOCK_WORDS * sizeof(uint32_t)) // bytes of the same
#define SAVE_READ_BYTES 65536 // bytes the checksum reads at a time; a multiple of its block of 32

/* The head of a run; its words follow. */
typedef struct { uint16_t zeros, words; } saveRun_t;

static uint32_t const save_commit = MAKEFOURCC('W', '3', 'O', 'K');

/* A block's coded size in bytes, its runs and what comes after its last whole word. A run takes a word more than it
 * holds only where the block begins: the head of any other stands for two zeros at least, or for the last word. One
 * buffer will do, since a game is written or read by one thread, between two of its frames. */
static uint32_t save_coded[1 + SAVE_BLOCK_WORDS + 1 + 1];

/* A record need not lie on a word's boundary. */
static uint32_t save_word(uint8_t const *bytes, uint32_t i) {
    uint32_t word;
    memcpy(&word, bytes + i * sizeof(word), sizeof(word));
    return word;
}

/* Codes `count` words into `out` and returns how many words that took. A single zero between others stays among them. */
static uint32_t save_pack_block(uint32_t *out, uint8_t const *bytes, uint32_t count) {
    uint32_t used = 0;
    for (uint32_t i = 0, start = 0; i < count; start = i) {
        while (i + 1 < count && !(save_word(bytes, i) | save_word(bytes, i + 1))) i += 2;
        while (i < count && !save_word(bytes, i)) i++;
        uint32_t const first = i;
        while (i < count && (save_word(bytes, i) || (i + 1 < count && save_word(bytes, i + 1)))) i++;
        saveRun_t const run = { (uint16_t)(first - start), (uint16_t)(i - first) };
        memcpy(out + used++, &run, sizeof(run));
        memcpy(out + used, bytes + first * sizeof(uint32_t), run.words * sizeof(uint32_t));
        used += run.words;
    }
    return used;
}

/* False unless the `size` words of runs hold exactly `count` words. */
static bool save_unpack_block(uint8_t *bytes, uint32_t count, uint32_t const *in, uint32_t size) {
    for (uint32_t i = 0; i < size;) {
        saveRun_t run;
        memcpy(&run, in + i++, sizeof(run));
        if (run.words > size - i || (uint32_t)run.zeros + run.words > count) return false;
        memset(bytes, 0, run.zeros * sizeof(uint32_t)), bytes += run.zeros * sizeof(uint32_t);
        memcpy(bytes, in + i, run.words * sizeof(uint32_t)), bytes += run.words * sizeof(uint32_t);
        i += run.words, count -= (uint32_t)run.zeros + run.words;
    }
    return !count;
}

bool SavePacked(FILE *f, void const *data, size_t size) {
    uint8_t const *bytes = data;
    for (size_t part; size; bytes += part, size -= part) {
        part = MIN(size, SAVE_BLOCK_BYTES);
        size_t const rest = part % sizeof(uint32_t);
        uint32_t const runs = save_pack_block(save_coded + 1, bytes, (uint32_t)(part / sizeof(uint32_t)));
        memcpy(save_coded + 1 + runs, bytes + part - rest, rest);
        save_coded[0] = (uint32_t)(runs * sizeof(uint32_t) + rest);
        if (fwrite(save_coded, 1, sizeof(uint32_t) + save_coded[0], f) != sizeof(uint32_t) + save_coded[0]) return false;
    }
    return true;
}

bool LoadPacked(FILE *f, void *data, size_t size) {
    uint8_t *bytes = data;
    for (size_t part; size; bytes += part, size -= part) {
        part = MIN(size, SAVE_BLOCK_BYTES);
        size_t const rest = part % sizeof(uint32_t);
        uint32_t coded;
        if (fread(&coded, sizeof(coded), 1, f) != 1 || coded > sizeof(save_coded) || coded % sizeof(uint32_t) != rest ||
            fread(save_coded, 1, coded, f) != coded || !save_unpack_block(bytes, (uint32_t)(part / sizeof(uint32_t)),
                                                                          save_coded, coded / sizeof(uint32_t))) return false;
        memcpy(bytes + part - rest, (uint8_t const *)save_coded + coded - rest, rest);
    }
    return true;
}

/* Four independent 64-bit FNV-style lanes over native words. Saves are raw native structs already, so native byte order
 * costs no portability; the lanes keep multiplies pipelined. Only the file's last block may be shorter than 32 bytes. */
static bool save_checksum(FILE *f, long size, uint32_t *sum) {
    static uint8_t bytes[SAVE_READ_BYTES];
    uint64_t lane[4], word[4];
    FOR_LOOP(i, 4) lane[i] = 0xcbf29ce484222325ull + i;
    if (fseek(f, 0, SEEK_SET)) return false;
    while (size > 0) {
        size_t const part = MIN((size_t)size, sizeof(bytes));
        size_t at = 0;
        if (fread(bytes, 1, part, f) != part) return false;
        for (; part - at >= sizeof(word); at += sizeof(word)) {
            memcpy(word, bytes + at, sizeof(word));
            FOR_LOOP(i, 4) lane[i] = (lane[i] ^ word[i]) * 0x100000001b3ull;
        }
        for (; at < part; at++) lane[0] = (lane[0] ^ bytes[at]) * 0x100000001b3ull;
        size -= (long)part;
    }
    for (int i = 1; i < 4; i++) lane[0] = (lane[0] ^ lane[i]) * 0x100000001b3ull;
    *sum = (uint32_t)(lane[0] ^ (lane[0] >> 32));
    return true;
}

/* A committed checksum rejects truncation and corruption before ReadGame mutates live state. */
bool WriteFooter(FILE *f) {
    long payload;
    saveFooter_t footer = { .commit = save_commit };
    return !fflush(f) && (payload = ftell(f)) >= 0 && save_checksum(f, payload, &footer.checksum) &&
           !fseek(f, 0, SEEK_END) && SaveBytes(f, &footer, sizeof(footer));
}

bool ReadFooter(FILE *f) {
    long const size = (long)sizeof(saveFooter_t);
    long payload;
    uint32_t sum;
    saveFooter_t footer;
    return !fseek(f, 0, SEEK_END) && (payload = ftell(f) - size) >= 0 && !fseek(f, payload, SEEK_SET) &&
           LoadBytes(f, &footer, sizeof(footer)) && footer.commit == save_commit && save_checksum(f, payload, &sum) &&
           sum == footer.checksum && !fseek(f, 0, SEEK_SET);
}

bool ReadPayloadEnd(FILE *f) {
    saveFooter_t footer;
    return LoadBytes(f, &footer, sizeof(footer)) && footer.commit == save_commit && fgetc(f) == EOF && !ferror(f);
}
