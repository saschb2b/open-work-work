/* test_casc.c - common/casc.c on a small storage that the test writes itself: one build, two path tables, one archive.
 * Nothing in it is from a real install. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <zlib.h>
#include "test.h"
#include "common/casc.h"
#ifdef _WIN32
#include <direct.h>
#define casc_mkdir(dir) _mkdir(dir)
#else
#define casc_mkdir(dir) mkdir(dir, 0755)
#endif

#define CASC_BUILD "abcd0000000000000000000000000001"

typedef struct { uint8_t data[4096]; uint32_t size; } cascBuf_t;

static char casc_dir[64]; /* of the running test alone: the parts of this suite run side by side */
static cascBuf_t casc_archive, casc_index; /* data.000 and the records of its .idx */

static void casc_put(cascBuf_t *b, void const *data, uint32_t size) { memcpy(b->data + b->size, data, size), b->size += size; }
static void casc_byte(cascBuf_t *b, uint8_t v) { casc_put(b, &v, 1); }
static void casc_big(cascBuf_t *b, uint32_t v, uint32_t bytes) { while (bytes--) casc_byte(b, (uint8_t)(v >> bytes * 8)); }
static void casc_little(cascBuf_t *b, uint32_t v) { FOR_LOOP(i, 4) casc_byte(b, (uint8_t)(v >> i * 8)); }
static void casc_key(cascBuf_t *b, uint8_t id) { FOR_LOOP(i, 9) casc_byte(b, id); }

static void casc_file(cstring_t name, void const *data, uint32_t size) {
    char path[256];
    snprintf(path, sizeof(path), "%s/%s", casc_dir, name);
    FILE *f = fopen(path, "wb");
    T_NOT_NULL(f);
    if (!f) return;
    T_EQ(fwrite(data, 1, size, f), size);
    fclose(f);
}

/* One span of the archive, its container given whole, and the index record that leads to it. */
static void casc_span(uint8_t id, cascBuf_t const *blte) {
    uint8_t const head[30] = { 0 };
    casc_key(&casc_index, id);
    casc_byte(&casc_index, 0);
    casc_big(&casc_index, casc_archive.size, 4);
    casc_little(&casc_index, blte->size + sizeof(head));
    casc_put(&casc_archive, head, sizeof(head));
    casc_put(&casc_archive, blte->data, blte->size);
}

/* A container without a chunk table, its one chunk of the given mode. */
static void casc_store(uint8_t id, char mode, void const *data, uint32_t size) {
    cascBuf_t b = { 0 };
    casc_put(&b, "BLTE\0\0\0\0", 8);
    casc_byte(&b, (uint8_t)mode);
    casc_put(&b, data, size);
    casc_span(id, &b);
}

/* Two chunks, the first plain and the second packed by zlib. */
static void casc_store_chunks(uint8_t id, cstring_t plain, cstring_t packed) {
    uint8_t const sum[16] = { 0 };
    uint8_t z[256];
    uLongf zsize = sizeof(z);
    uint32_t const n = (uint32_t)strlen(plain), m = (uint32_t)strlen(packed);
    cascBuf_t b = { 0 };
    T_EQ(compress(z, &zsize, (uint8_t const *)packed, m), Z_OK);
    casc_put(&b, "BLTE", 4), casc_big(&b, 12 + 2 * 24, 4), casc_byte(&b, 0x0f), casc_big(&b, 2, 3);
    casc_big(&b, n + 1, 4), casc_big(&b, n, 4), casc_put(&b, sum, 16);
    casc_big(&b, (uint32_t)zsize + 1, 4), casc_big(&b, m, 4), casc_put(&b, sum, 16);
    casc_byte(&b, 'N'), casc_put(&b, plain, n);
    casc_byte(&b, 'Z'), casc_put(&b, z, (uint32_t)zsize);
    casc_span(id, &b);
}

/* A path of a table: its name and, after a marker, where its spans are listed or how long its folder is. */
static void casc_path(cascBuf_t *b, cstring_t name, bool folder, uint32_t value) {
    casc_byte(b, (uint8_t)strlen(name)), casc_put(b, name, (uint32_t)strlen(name));
    if (folder) casc_byte(b, 0);
    casc_byte(b, 0xff), casc_big(b, folder ? 0x80000000u | (value + 4) : value, 4);
}

/* A file's spans: keys at the given places of the key table. */
static uint32_t casc_spans(cascBuf_t *b, uint8_t count, uint8_t first) {
    uint32_t const at = b->size;
    casc_byte(b, count);
    FOR_LOOP(i, count) casc_big(b, 0, 4), casc_big(b, 0, 4), casc_byte(b, (uint8_t)((first + i) * 9));
    return at;
}

static cascBuf_t casc_table(cascBuf_t const *paths, cascBuf_t const *files, cascBuf_t const *keys) {
    cascBuf_t b = { 0 };
    casc_put(&b, "TVFS\1\46\11\11", 8), casc_big(&b, 0, 4); /* version, size of the head, sizes of the keys; flags */
    casc_big(&b, 38, 4), casc_big(&b, paths->size, 4);
    casc_big(&b, 38 + paths->size, 4), casc_big(&b, files->size, 4);
    casc_big(&b, 38 + paths->size + files->size, 4), casc_big(&b, keys->size, 4);
    casc_big(&b, 0, 2);
    casc_put(&b, paths->data, paths->size), casc_put(&b, files->data, files->size), casc_put(&b, keys->data, keys->size);
    return b;
}

static void casc_write_index(cstring_t name, uint32_t size) {
    cascBuf_t b = { 0 };
    uint8_t const pad[28] = { 0 };
    casc_little(&b, 16), casc_put(&b, pad, 4 + 16 + 8); /* the head and its filling up to 32 bytes */
    casc_little(&b, size), casc_little(&b, 0);
    casc_put(&b, casc_index.data, size), casc_put(&b, pad, sizeof(pad));
    casc_file(name, b.data, b.size);
}

enum { ROOT = 1, NESTED, SHORT, LONG_A, LONG_B, LOCKED, ABSENT };

/* war3.w3mod:units/short.txt, .../long.txt of two spans, .../locked.txt encrypted, .../absent.txt not downloaded. With
 * `far_table` the nested table says its spans lie where the sum of place and length wraps back into the file. */
static void casc_install(cstring_t test, bool far_table) {
    static cstring_t const dirs[] = { "", "/Data", "/Data/data", "/Data/config", "/Data/config/ab", "/Data/config/ab/cd" };
    static char const info[] = "Branch!STRING:0|Active!DEC:1|Build Key!HEX:16\nus|0|ffff0000000000000000000000000009\n"
        "us|1|" CASC_BUILD "\n";
    static char const config[] = "# Build Configuration\n\n"
        "vfs-root = 00000000000000000000000000000000 01010101010101010100000000000000\nvfs-root-size = 1 1\n"
        "vfs-1 = 00000000000000000000000000000000 02020202020202020200000000000000\nvfs-1-size = 1 1\n";
    cascBuf_t paths = { 0 }, inner = { 0 }, files = { 0 }, keys = { 0 }, table;
    snprintf(casc_dir, sizeof(casc_dir), "build/tests/casc-%s", test);
    casc_mkdir("build"), casc_mkdir("build/tests");
    FOR_LOOP(i, sizeof(dirs) / sizeof(*dirs)) {
        char path[128];
        snprintf(path, sizeof(path), "%s%s", casc_dir, dirs[i]);
        casc_mkdir(path);
    }
    memset(&casc_archive, 0, sizeof(casc_archive)), memset(&casc_index, 0, sizeof(casc_index));

    casc_path(&paths, "war3.w3mod", false, casc_spans(&files, 1, 0));
    casc_key(&keys, NESTED);
    table = casc_table(&paths, &files, &keys);
    casc_store(ROOT, 'N', table.data, table.size);

    memset(&paths, 0, sizeof(paths)), memset(&files, 0, sizeof(files)), memset(&keys, 0, sizeof(keys));
    casc_path(&inner, "short.txt", false, casc_spans(&files, 1, 0));
    casc_path(&inner, "long.txt", false, casc_spans(&files, 2, 1));
    casc_path(&inner, "locked.txt", false, casc_spans(&files, 1, 3));
    casc_path(&inner, "absent.txt", false, casc_spans(&files, 1, 4));
    for (uint8_t id = SHORT; id <= ABSENT; id++) casc_key(&keys, id);
    casc_path(&paths, "units", true, inner.size);
    casc_put(&paths, inner.data, inner.size);
    table = casc_table(&paths, &files, &keys);
    if (far_table) memset(table.data + 20, 0xff, 3), table.data[23] = 0, memset(table.data + 24, 0, 2), table.data[26] = 1;
    casc_store(NESTED, 'N', table.data, table.size);

    casc_store(SHORT, 'N', "footman", 7);
    casc_store_chunks(LONG_A, "one ", "two ");
    casc_store(LONG_B, 'N', "three", 5);
    casc_store(LOCKED, 'E', "secret", 6);

    casc_file(".build.info", info, sizeof(info) - 1);
    casc_file("Data/config/ab/cd/" CASC_BUILD, config, sizeof(config) - 1);
    casc_file("Data/data/data.000", casc_archive.data, casc_archive.size);
    casc_write_index("Data/data/0000000001.idx", 18); /* an older one, which knows the root alone */
    casc_write_index("Data/data/000001a000.idx", casc_index.size);
    casc_write_index("Data/data/00ffffffff.idx.tmp", 18); /* no index: an update that did not end */
}

cstring_t test_casc_install(void) { /* test_reforged_files.c */
    casc_install("reforged", false);
    return casc_dir;
}

static void casc_expect(casc_t const *casc, cstring_t name, cstring_t want) {
    uint32_t size = 99;
    char *data = Casc_Read(casc, name, &size);
    T_EQ(size, want ? strlen(want) : 0);
    if (want) T_STREQ(data, want);
    else T_NULL(data);
    free(data);
}

TEST(casc, files_are_found_by_name_and_joined_from_their_parts) {
    casc_install("found", false);
    casc_t *casc = Casc_Open(casc_dir);
    T_NOT_NULL(casc);
    T_EQ(Casc_Count(casc), 4);
    casc_expect(casc, "war3.w3mod:units/short.txt", "footman");
    casc_expect(casc, "WAR3.w3mod:Units\\Short.TXT", "footman");
    casc_expect(casc, "war3.w3mod:units/long.txt", "one two three");
    Casc_Close(casc);
}

TEST(casc, what_the_install_lacks_or_locks_is_absent) {
    casc_install("absent", false);
    casc_t *casc = Casc_Open(casc_dir);
    T_NOT_NULL(casc);
    T_ASSERT(!Casc_Has(casc, "war3.w3mod:units/none.txt"));
    casc_expect(casc, "war3.w3mod:units/none.txt", NULL);
    T_ASSERT(Casc_Has(casc, "war3.w3mod:units/absent.txt"));
    casc_expect(casc, "war3.w3mod:units/absent.txt", NULL);
    casc_expect(casc, "war3.w3mod:units/locked.txt", NULL);
    Casc_Close(casc);
}

TEST(casc, a_folder_without_an_install_does_not_open) {
    T_NULL(Casc_Open("build/tests/no-such-install"));
    T_EQ(Casc_Count(NULL), 0);
    T_ASSERT(!Casc_Has(NULL, "war3.w3mod:units/short.txt"));
    casc_expect(NULL, "war3.w3mod:units/short.txt", NULL);
    Casc_Close(NULL);
}

TEST(casc, a_cut_archive_gives_no_bytes) {
    casc_install("cut", false);
    casc_file("Data/data/data.000", casc_archive.data, casc_archive.size - 8); /* inside the last span, locked.txt */
    casc_t *casc = Casc_Open(casc_dir);
    T_NOT_NULL(casc);
    casc_expect(casc, "war3.w3mod:units/locked.txt", NULL);
    casc_expect(casc, "war3.w3mod:units/short.txt", "footman");
    Casc_Close(casc);
}

/* The check added the two and compared the sum, which wrapped: the reader then looked 4 GB past the table. */
TEST(casc, a_table_that_points_outside_its_file_is_left_out) {
    casc_install("far", true);
    T_NULL(Casc_Open(casc_dir));
}
