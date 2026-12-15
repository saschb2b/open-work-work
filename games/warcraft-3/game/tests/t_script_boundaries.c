#ifdef BZ_TESTS
#include "t_utils.h"

static bool sb_storage(gameStorageKind_t kind, gameStorageAccess_t access, cstring_t name, string_t out, uint32_t size) {
    return kind == GAME_STORAGE_MAP_DATA && access == GAME_STORAGE_WRITE &&
           strlcpy(out, Test_TempPath(name), size) < size;
}

static void sb_check_batch(cstring_t boundary) {
    char script[512], text[512] = {0};
    __typeof__(gi.StoragePath) storage = gi.StoragePath;
    setup_test_world();
    gi.StoragePath = sb_storage;
    snprintf(script, sizeof(script),
        "function main takes nothing returns nothing\n"
        "  call PreloadGenClear()\n"
        "  call Preload(\"previous batch\")\n"
        "  call %s\n"
        "  call Preload(\"next batch\")\n"
        "  call PreloadGenEnd(\"batch.txt\")\n"
        "endfunction\n", boundary);
    bool ok = run_test_jass_reforged(script);
    gi.StoragePath = storage;
    G_PreloadReset();
    FILE *f = fopen(Test_TempPath("batch.txt"), "rb");
    if (f) {
        text[fread(text, 1, sizeof(text) - 1, f)] = '\0';
        fclose(f);
        remove(Test_TempPath("batch.txt"));
    }
    T_ASSERT(ok);
    T_ASSERT(strstr(text, "next batch") != NULL);
    T_ASSERT(strstr(text, "previous batch") == NULL);
}

TEST(wc3_script_boundaries, start_clears_the_record) { sb_check_batch("PreloadStart()"); }
TEST(wc3_script_boundaries, end_clears_the_record) { sb_check_batch("PreloadEnd(0.0)"); }

TEST(wc3_script_boundaries, named_automation_calls_return_to_the_trigger) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "native AutomationTestStart takes string testName returns nothing\n"
        "native AutomationTestEnd takes string testName returns nothing\n"
        "function main takes nothing returns nothing\n"
        "  call AutomationTestStart(\"Boundary\")\n"
        "  call AutomationTestEnd(\"Boundary\")\n"
        "endfunction\n"));
}
#endif
