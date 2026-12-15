#ifdef BZ_TESTS
#include "t_utils.h"

/* Missing and explicitly null values read the same, but only the saved null occupies a string slot. */
TEST(wc3_jass_stored_strings, hashtable_string_presence_distinguishes_null_empty_and_missing) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local hashtable t = InitHashtable()\n"
        "  call SaveStr(t, 1, 3, null)\n"
        "  call SaveStr(t, 1, 4, \"\")\n"
        "  call BJassAssert(HaveSavedString(t, 1, 3), \"saved null occupies a string slot\")\n"
        "  call BJassAssert(LoadStr(t, 1, 3) == null, \"saved null reads back as null\")\n"
        "  call BJassAssert(HaveSavedString(t, 1, 4) and LoadStr(t, 1, 4) == \"\", \"empty is present\")\n"
        "  call BJassAssert(not HaveSavedString(t, 0, 0) and LoadStr(t, 0, 0) == null, \"missing reads null\")\n"
        "  call BJassAssert(null != \"\", \"null is distinct from empty\")\n"
        "  call RemoveSavedString(t, 1, 3)\n"
        "  call BJassAssert(not HaveSavedString(t, 1, 3) and LoadStr(t, 1, 3) == null, \"null slot removed\")\n"
        "endfunction\n"));
}

TEST(wc3_jass_stored_strings, missing_game_cache_string_reads_null) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local gamecache c = InitGameCache(\"stored-strings-test.w3v\")\n"
        "  local string missing = GetStoredString(c, \"m\", \"k\")\n"
        "  call BJassAssert(missing == null and missing != \"\", \"cache miss reads null\")\n"
        "  call BJassAssert(StoreString(c, \"m\", \"k\", \"\"), \"store empty\")\n"
        "  call BJassAssert(HaveStoredString(c, \"m\", \"k\"), \"empty cache string is present\")\n"
        "  call BJassAssert(GetStoredString(c, \"m\", \"k\") == \"\", \"cache keeps empty\")\n"
        "  call BJassAssert(StoreString(c, \"m\", \"k\", \"text\"), \"store text\")\n"
        "  call BJassAssert(GetStoredString(c, \"m\", \"k\") == \"text\", \"cache keeps text\")\n"
        "endfunction\n"));
}

/* Overwrites of the same keys exercise the stored null flag in both directions before the save. */
TEST(wc3_jass_stored_strings, hashtable_null_empty_and_text_survive_a_save) {
    cstring_t path = Test_TempPath("wc3-hashtable-null-strings.sav");
    bool const loaded = run_test_jass(
        "globals\n"
        "  hashtable t = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  set t = InitHashtable()\n"
        "  call SaveStr(t, 1, 1, \"old\")\n"
        "  call SaveStr(t, 1, 1, null)\n"
        "  call SaveStr(t, 1, 2, null)\n"
        "  call SaveStr(t, 1, 2, \"\")\n"
        "  call SaveStr(t, 1, 3, null)\n"
        "  call SaveStr(t, 1, 3, \"text\")\n"
        "  call SaveStr(t, 1, 4, null)\n"
        "  call RemoveSavedString(t, 1, 4)\n"
        "endfunction\n"
        "function Erase takes nothing returns nothing\n"
        "  call FlushChildHashtable(t, 1)\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(HaveSavedString(t, 1, 1) and LoadStr(t, 1, 1) == null, \"saved null\")\n"
        "  call BJassAssert(HaveSavedString(t, 1, 2) and LoadStr(t, 1, 2) == \"\", \"saved empty\")\n"
        "  call BJassAssert(LoadStr(t, 1, 3) == \"text\", \"saved text\")\n"
        "  call BJassAssert(not HaveSavedString(t, 1, 4) and LoadStr(t, 1, 4) == null, \"removed before save\")\n"
        "endfunction\n");
    T_ASSERT(loaded);
    if (!loaded)
        return;

    bool const saved = WriteGame(path);
    T_ASSERT(saved);
    if (saved) {
        jass_callbyname(level.vm, "Erase", false);
        T_ASSERT(!jass_rterror_pending(level.vm));
        bool const restored = ReadGame(path);
        T_ASSERT(restored);
        if (restored) {
            jass_callbyname(level.vm, "Verify", false);
            T_ASSERT(!jass_rterror_pending(level.vm));
        }
    }
    remove(path);
}
#endif
