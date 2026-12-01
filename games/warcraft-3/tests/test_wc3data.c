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
static void wc3data_touch(cstring_t dir, cstring_t name, cstring_t text) {
    char path[MAX_PATHLEN + 64];
    FILE *f;
    snprintf(path, sizeof(path), "%s/%s", dir, name);
    if ((f = fopen(path, "w"))) {
        fputs(text, f);
        fclose(f);
    }
}

TEST(wc3data, classic_folders_play_whatever_the_case_of_the_names) {
    char dir[MAX_PATHLEN];
    wc3Data_t data;
    char line[128];

    snprintf(dir, sizeof(dir), "%s", Test_TempPath("wc3data-cd"));
    test_mkdir(dir);
    wc3data_touch(dir, "WAR3.MPQ", "MPQ");
    wc3data_touch(dir, "war3local.mpq", "MPQ");
    T_ASSERT(WC3Data_Probe(dir, &data));
    T_ASSERT(data.roc);
    T_ASSERT(!data.tft);
    T_ASSERT(data.localized);
    WC3Data_Describe(&data, line, sizeof(line));
    T_STREQ(line, "Reign of Chaos");

    wc3data_touch(dir, "War3x.mpq", "MPQ");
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
