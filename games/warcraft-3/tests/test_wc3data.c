#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define test_mkdir(path) _mkdir(path)
#else
#define test_mkdir(path) mkdir(path, 0755)
#endif
#include "common.h"
#include "common/wc3data.h"
#include "test.h"

/* First-run setup: which folders can start the game, and what the player is told about the others. */
/* A minimal MPQ: the header's archive size (bytes 8-11) says how long a complete file is. */
static void wc3data_mpq(cstring_t dir, cstring_t name, uint32_t archive_size, uint32_t file_size) {
    char path[MAX_PATHLEN + 64];
    uint8_t bytes[64] = { 'M', 'P', 'Q', 0x1a, 32, 0, 0, 0 };
    FILE *f;
    bytes[8] = (uint8_t)archive_size; bytes[9] = (uint8_t)(archive_size >> 8);
    bytes[10] = (uint8_t)(archive_size >> 16); bytes[11] = (uint8_t)(archive_size >> 24);
    snprintf(path, sizeof(path), "%s/%s", dir, name);
    if ((f = fopen(path, "wb"))) {
        fwrite(bytes, 1, MIN(file_size, sizeof(bytes)), f);
        fclose(f);
    }
}

static void wc3data_touch(cstring_t dir, cstring_t name, cstring_t text) {
    char path[MAX_PATHLEN + 64];
    FILE *f;
    snprintf(path, sizeof(path), "%s/%s", dir, name);
    if ((f = fopen(path, "w"))) {
        fputs(text, f);
        fclose(f);
    }
}

/* A made-up install the launcher's tests (test_launcher.c) play from: Reign of Chaos, and The Frozen Throne when tft.
 * Its archives are headers only: WC3Data_Probe takes them, a game could not load them. */
void test_wc3data_install(cstring_t dir, bool tft) {
    test_mkdir(dir);
    wc3data_mpq(dir, "War3.mpq", 64, 64);
    wc3data_touch(dir, "War3Local.mpq", "MPQ");
    if (!tft) return;
    wc3data_mpq(dir, "War3x.mpq", 64, 64);
    wc3data_touch(dir, "War3xLocal.mpq", "MPQ");
}

TEST(wc3data, classic_folders_play_whatever_the_case_of_the_names) {
    char dir[MAX_PATHLEN];
    wc3Data_t data;
    char line[128];

    snprintf(dir, sizeof(dir), "%s", Test_TempPath("wc3data-cd"));
    test_mkdir(dir);
    wc3data_mpq(dir, "WAR3.MPQ", 64, 64);
    wc3data_touch(dir, "war3local.mpq", "MPQ");
    T_ASSERT(WC3Data_Probe(dir, &data));
    T_ASSERT(data.roc);
    T_ASSERT(!data.tft);
    T_ASSERT(data.localized);
    WC3Data_Describe(&data, line, sizeof(line));
    T_STREQ(line, "Reign of Chaos");

    wc3data_mpq(dir, "War3x.mpq", 64, 64);
    T_ASSERT(WC3Data_Probe(dir, &data));
    T_ASSERT(!data.tft); /* half a pair: War3xLocal.mpq is still missing */
    T_ASSERT(strstr(data.problem, "War3xLocal.mpq") != NULL);
    wc3data_touch(dir, "War3xLocal.mpq", "MPQ");
    wc3data_touch(dir, ".build.info",
                  "Branch!STRING:0|Active!DEC:1|Build Key!HEX:16|Version!STRING:0|Product!STRING:0\n"
                  "eu|1|881acef94a4b390f37b7d0429c4a77c4|1.29.2.9232-legacy-tft|\n");
    T_ASSERT(WC3Data_Probe(dir, &data));
    T_ASSERT(data.tft);
    T_STREQ(data.version, "1.29.2.9232-legacy-tft");
    WC3Data_Describe(&data, line, sizeof(line));
    T_STREQ(line, "Reign of Chaos + The Frozen Throne (1.29.2)");
}

TEST(wc3data, reforged_and_empty_folders_are_explained_not_played) {
    char dir[MAX_PATHLEN], sub[MAX_PATHLEN + 16];
    wc3Data_t data;
    char line[128];

    snprintf(dir, sizeof(dir), "%s", Test_TempPath("wc3data-reforged"));
    test_mkdir(dir);
    snprintf(sub, sizeof(sub), "%s/_retail_", dir);
    test_mkdir(sub);
    T_ASSERT(!WC3Data_Probe(dir, &data));
    T_ASSERT(data.reforged);
    WC3Data_Describe(&data, line, sizeof(line));
    T_ASSERT(strstr(line, "Reforged") != NULL);

    snprintf(dir, sizeof(dir), "%s", Test_TempPath("wc3data-empty"));
    test_mkdir(dir);
    T_ASSERT(!WC3Data_Probe(dir, &data));
    T_ASSERT(!data.reforged);
    T_ASSERT(!WC3Data_Probe(NULL, &data));
}

TEST(wc3data, incomplete_or_damaged_archives_are_caught_before_loading) {
    char dir[MAX_PATHLEN];
    wc3Data_t data;

    snprintf(dir, sizeof(dir), "%s", Test_TempPath("wc3data-truncated"));
    test_mkdir(dir);
    wc3data_mpq(dir, "War3.mpq", 40u << 20, 64); /* the header promises 40 MB, the copy stopped at 64 bytes */
    T_ASSERT(!WC3Data_Probe(dir, &data));
    T_ASSERT(strstr(data.problem, "incomplete") != NULL);

    snprintf(dir, sizeof(dir), "%s", Test_TempPath("wc3data-damaged"));
    test_mkdir(dir);
    wc3data_touch(dir, "War3.mpq", "not an archive at all, just text");
    T_ASSERT(!WC3Data_Probe(dir, &data));
    T_ASSERT(strstr(data.problem, "damaged") != NULL);
}
