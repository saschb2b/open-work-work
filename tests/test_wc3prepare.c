/*
 * test_wc3prepare.c - RecompLauncher's headless `-prepare` setup step (common/wc3prepare.c, docs/recomplauncher.md):
 * argument parsing, deep MPQ verification with `wrong-input game` reasons, Maps/saves folder creation, and fast-path
 * update re-runs via prepared.txt.
 */

#include "common/common.h"
#include "common/mpq.h"
#include "common/wc3prepare.h"
#include "test.h"

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define prep_mkdir(path) _mkdir(path)
#else
#include <unistd.h>
#define prep_mkdir(path) mkdir(path, 0755)
#endif

static bool prep_exists(cstring_t path) { struct stat st; return stat(path, &st) == 0; }
static bool prep_isdir(cstring_t path) { struct stat st; return stat(path, &st) == 0 && S_ISDIR(st.st_mode); }

static void prep_write_bytes(cstring_t dir, cstring_t name, void const *data, size_t size) {
    char path[MAX_PATHLEN + 64];
    FILE *f;
    snprintf(path, sizeof(path), "%s/%s", dir, name);
    if ((f = fopen(path, "wb"))) {
        fwrite(data, 1, size, f);
        fclose(f);
    }
}

static void prep_make_header_only_mpq(cstring_t dir, cstring_t name, uint32_t archive_size) {
    uint8_t bytes[64] = { 'M', 'P', 'Q', 0x1a, 32, 0, 0, 0 };
    bytes[8] = (uint8_t)archive_size; bytes[9] = (uint8_t)(archive_size >> 8);
    bytes[10] = (uint8_t)(archive_size >> 16); bytes[11] = (uint8_t)(archive_size >> 24);
    /* Point hash table past EOF so SFileOpenArchive rejects the header-only stub while WC3Data_Probe accepts it. */
    bytes[16] = 0x00; bytes[17] = 0x10; bytes[24] = 16; bytes[28] = 16;
    prep_write_bytes(dir, name, bytes, sizeof(bytes));
}

static void prep_make_mpq(cstring_t dir, cstring_t name, cstring_t const *entries, uint32_t count) {
    char path[MAX_PATHLEN + 64];
    handle_t mpq = NULL;
    snprintf(path, sizeof(path), "%s/%s", dir, name);
    remove(path);
    T_ASSERT(SFileCreateArchive(path, 0, 16, &mpq) && mpq);
    FOR_LOOP(i, count) {
        cstring_t const body = "placeholder-wc3-content";
        T_ASSERT(SFileAddFileFromBuffer(mpq, entries[i], body, (uint32_t)strlen(body)));
    }
    T_ASSERT(SFileCloseArchive(mpq));
}

/* Run WC3Prepare_Run capturing stdout lines into `buf` (NUL-terminated) and return its exit code. */
static int prep_run(cstring_t data_dir, cstring_t home_dir, string_t buf, size_t cap) {
    char log_path[MAX_PATHLEN + 64];
    FILE *f;
    int rc;
    size_t n = 0;

    snprintf(log_path, sizeof(log_path), "%s", Test_TempPath("wc3prepare-out.txt"));
    f = fopen(log_path, "wb+");
    T_ASSERT(f != NULL);
    rc = WC3Prepare_Run(data_dir, home_dir, f);
    rewind(f);
    if (cap) {
        n = fread(buf, 1, cap - 1, f);
        buf[n] = '\0';
    }
    fclose(f);
    return rc;
}

TEST(wc3prepare, parses_prepare_and_data_args) {
    cstring_t data = "unset";
    cstring_t const a1[] = { "openwarcraft3", "-prepare", "-data", "/games/wc3" };
    cstring_t const a2[] = { "openwarcraft3", "-data=/games/wc3", "-prepare" };
    cstring_t const a3[] = { "openwarcraft3", "-prepare" };
    cstring_t const a4[] = { "openwarcraft3", "-data", "/games/wc3", "-tft" };

    T_ASSERT(WC3Prepare_ParseArgs(4, a1, &data));
    T_STREQ(data, "/games/wc3");
    T_ASSERT(WC3Prepare_ParseArgs(3, a2, &data));
    T_STREQ(data, "/games/wc3");
    T_ASSERT(WC3Prepare_ParseArgs(2, a3, &data));
    T_ASSERT(data == NULL);
    T_ASSERT(!WC3Prepare_ParseArgs(4, a4, &data));
}

TEST(wc3prepare, rejects_missing_reforged_truncated_and_corrupt_archives) {
    char dir[MAX_PATHLEN], sub[MAX_PATHLEN + 32], home[MAX_PATHLEN], out[2048];

    snprintf(home, sizeof(home), "%s", Test_TempPath("prep-bad-home"));
    prep_mkdir(home);
    T_EQ(prep_run(NULL, home, out, sizeof(out)), 1);
    T_ASSERT(strstr(out, "wrong-input game ") != NULL);

    snprintf(dir, sizeof(dir), "%s", Test_TempPath("prep-reforged"));
    prep_mkdir(dir);
    snprintf(sub, sizeof(sub), "%s/_retail_", dir);
    prep_mkdir(sub);
    T_EQ(prep_run(dir, home, out, sizeof(out)), 1);
    T_ASSERT(strstr(out, "wrong-input game ") != NULL && strstr(out, "Reforged") != NULL);

    snprintf(dir, sizeof(dir), "%s", Test_TempPath("prep-empty"));
    prep_mkdir(dir);
    T_EQ(prep_run(dir, home, out, sizeof(out)), 1);
    T_ASSERT(strstr(out, "wrong-input game ") != NULL && strstr(out, "War3.mpq") != NULL);

    snprintf(dir, sizeof(dir), "%s", Test_TempPath("prep-trunc"));
    prep_mkdir(dir);
    prep_make_header_only_mpq(dir, "War3.mpq", 40u << 20);
    T_EQ(prep_run(dir, home, out, sizeof(out)), 1);
    T_ASSERT(strstr(out, "wrong-input game ") != NULL && strstr(out, "incomplete") != NULL);

    snprintf(dir, sizeof(dir), "%s", Test_TempPath("prep-text"));
    prep_mkdir(dir);
    prep_write_bytes(dir, "War3.mpq", "not an mpq", 10);
    T_EQ(prep_run(dir, home, out, sizeof(out)), 1);
    T_ASSERT(strstr(out, "wrong-input game ") != NULL && strstr(out, "damaged") != NULL);

    /* Passes header+length probe, fails SFileOpenArchive because its hash table is past EOF. */
    snprintf(dir, sizeof(dir), "%s", Test_TempPath("prep-corrupt"));
    prep_mkdir(dir);
    prep_make_header_only_mpq(dir, "War3.mpq", 64);
    T_EQ(prep_run(dir, home, out, sizeof(out)), 1);
    T_ASSERT(strstr(out, "wrong-input game ") != NULL && strstr(out, "cannot be opened") != NULL);

    /* Valid MPQ container but missing core Warcraft III files. */
    snprintf(dir, sizeof(dir), "%s", Test_TempPath("prep-nocore"));
    prep_mkdir(dir);
    cstring_t const junk[] = { "unrelated.txt" };
    prep_make_mpq(dir, "War3.mpq", junk, 1);
    T_EQ(prep_run(dir, home, out, sizeof(out)), 1);
    T_ASSERT(strstr(out, "wrong-input game ") != NULL && strstr(out, "missing core") != NULL);
}

TEST(wc3prepare, verifies_install_creates_folders_and_skips_unchanged_rerun) {
    char dir[MAX_PATHLEN], home[MAX_PATHLEN], path[MAX_PATHLEN + 32], out[2048];
    cstring_t const war3_files[] = { "UI\\war3skins.txt", "Scripts\\common.j" };
    cstring_t const local_files[] = { "UI\\FrameDef\\GlobalStrings.fdf" };

    snprintf(dir, sizeof(dir), "%s", Test_TempPath("prep-roc-data"));
    snprintf(home, sizeof(home), "%s", Test_TempPath("prep-roc-home"));
    prep_mkdir(dir);
    prep_mkdir(home);
    prep_make_mpq(dir, "War3.mpq", war3_files, 2);
    prep_make_mpq(dir, "War3Local.mpq", local_files, 1);

    T_EQ(prep_run(dir, home, out, sizeof(out)), 0);
    T_ASSERT(strstr(out, "progress 0.15 Checking War3.mpq") != NULL);
    T_ASSERT(strstr(out, "progress 0.35 Checking War3Local.mpq") != NULL);
    T_ASSERT(strstr(out, "progress 1 Ready (Reign of Chaos)") != NULL);

    snprintf(path, sizeof(path), "%s/Maps/Download", home);
    T_ASSERT(prep_isdir(path));
    snprintf(path, sizeof(path), "%s/saves", home);
    T_ASSERT(prep_isdir(path));
    snprintf(path, sizeof(path), "%s/prepared.txt", home);
    T_ASSERT(prep_exists(path));

    /* Unchanged copy on update re-run finishes immediately without re-opening archives. */
    T_EQ(prep_run(dir, home, out, sizeof(out)), 0);
    T_ASSERT(strstr(out, "progress 1 Already built") != NULL);
    T_ASSERT(strstr(out, "Checking War3.mpq") == NULL);
}

TEST(wc3prepare, checks_expansion_pair_and_clears_stale_stamp_on_failure) {
    char dir[MAX_PATHLEN], home[MAX_PATHLEN], done[MAX_PATHLEN + 32], out[2048];
    cstring_t const war3_files[] = { "UI\\war3skins.txt" };
    cstring_t const local_files[] = { "UI\\FrameDef\\GlobalStrings.fdf" };
    cstring_t const tft_files[] = { "Melee_V0\\Units\\UnitBalance.slk" };

    snprintf(dir, sizeof(dir), "%s", Test_TempPath("prep-tft-data"));
    snprintf(home, sizeof(home), "%s", Test_TempPath("prep-tft-home"));
    snprintf(done, sizeof(done), "%s/prepared.txt", home);
    prep_mkdir(dir);
    prep_mkdir(home);
    prep_make_mpq(dir, "War3.mpq", war3_files, 1);
    prep_make_mpq(dir, "War3Local.mpq", local_files, 1);
    T_EQ(prep_run(dir, home, out, sizeof(out)), 0);
    T_ASSERT(prep_exists(done));

    /* Half-copied TFT (War3x.mpq without War3xLocal.mpq) fails and removes stale prepared.txt. */
    prep_make_mpq(dir, "War3x.mpq", tft_files, 1);
    T_EQ(prep_run(dir, home, out, sizeof(out)), 1);
    T_ASSERT(strstr(out, "wrong-input game ") != NULL && strstr(out, "War3xLocal.mpq is missing") != NULL);
    T_ASSERT(!prep_exists(done));

    /* Damaged War3xLocal.mpq is caught before play. */
    prep_write_bytes(dir, "War3xLocal.mpq", "corrupt", 7);
    T_EQ(prep_run(dir, home, out, sizeof(out)), 1);
    T_ASSERT(strstr(out, "wrong-input game ") != NULL && strstr(out, "War3xLocal.mpq is damaged") != NULL);
    T_ASSERT(!prep_exists(done));

    /* Complete TFT copy succeeds and caches the updated stamp. */
    prep_make_mpq(dir, "War3xLocal.mpq", local_files, 1);
    T_EQ(prep_run(dir, home, out, sizeof(out)), 0);
    T_ASSERT(strstr(out, "progress 0.55 Checking War3x.mpq") != NULL);
    T_ASSERT(strstr(out, "progress 0.75 Checking War3xLocal.mpq") != NULL);
    T_ASSERT(strstr(out, "progress 1 Ready (Reign of Chaos + The Frozen Throne)") != NULL);
    T_ASSERT(prep_exists(done));
    T_EQ(prep_run(dir, home, out, sizeof(out)), 0);
    T_ASSERT(strstr(out, "progress 1 Already built") != NULL);
}

TEST(wc3prepare, rejects_missing_war3local_unless_strings_are_in_war3) {
    char dir[MAX_PATHLEN], home[MAX_PATHLEN], out[2048];
    cstring_t const only_skins[] = { "UI\\war3skins.txt" };
    cstring_t const combined[] = { "UI\\war3skins.txt", "UI\\FrameDef\\GlobalStrings.fdf" };

    snprintf(dir, sizeof(dir), "%s", Test_TempPath("prep-nolocal"));
    snprintf(home, sizeof(home), "%s", Test_TempPath("prep-nolocal-home"));
    prep_mkdir(dir);
    prep_mkdir(home);
    prep_make_mpq(dir, "War3.mpq", only_skins, 1);
    T_EQ(prep_run(dir, home, out, sizeof(out)), 1);
    T_ASSERT(strstr(out, "wrong-input game ") != NULL && strstr(out, "War3Local.mpq is missing") != NULL);

    prep_make_mpq(dir, "War3.mpq", combined, 2);
    T_EQ(prep_run(dir, home, out, sizeof(out)), 0);
    T_ASSERT(strstr(out, "progress 1 Ready (Reign of Chaos)") != NULL);
}
