#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_jass_flush_tables, parent_flush_retires_table_but_child_flush_leaves_it_live) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local hashtable ht = InitHashtable()\n"
        "  local hashtable other = null\n"
        "  call SaveInteger(ht, 1, 1, 11)\n"
        "  call SaveInteger(ht, 2, 1, 21)\n"
        "  call FlushChildHashtable(ht, 1)\n"
        "  call BJassAssert(not HaveSavedInteger(ht, 1, 1), \"child flushed\")\n"
        "  call BJassAssert(LoadInteger(ht, 2, 1) == 21, \"other child kept\")\n"
        "  call SaveInteger(ht, 1, 1, 55)\n"
        "  call BJassAssert(LoadInteger(ht, 1, 1) == 55, \"child can be reused\")\n"
        "  call SaveStr(ht, 2, 2, null)\n"
        "  call BJassAssert(HaveSavedString(ht, 2, 2), \"live table stores null\")\n"
        "  call FlushParentHashtable(ht)\n"
        "  call BJassAssert(not HaveSavedString(ht, 2, 2), \"whole flush removes saved null\")\n"
        "  call SaveInteger(ht, 3, 3, 33)\n"
        "  call BJassAssert(LoadInteger(ht, 3, 3) == 0, \"whole flush blocks new keys\")\n"
        "  call BJassAssert(not HaveSavedInteger(ht, 3, 3), \"new key has no slot\")\n"
        "  call SaveInteger(ht, 1, 1, 44)\n"
        "  call BJassAssert(LoadInteger(ht, 1, 1) == 0, \"whole flush blocks former keys\")\n"
        "  call SaveStr(ht, 4, 4, \"s\")\n"
        "  call BJassAssert(LoadStr(ht, 4, 4) == null, \"later string reads null\")\n"
        "  call SaveStr(ht, 4, 4, null)\n"
        "  call BJassAssert(not HaveSavedString(ht, 4, 4), \"later null has no slot\")\n"
        "  call FlushChildHashtable(ht, 3)\n"
        "  call SaveInteger(ht, 3, 3, 33)\n"
        "  call BJassAssert(LoadInteger(ht, 3, 3) == 0, \"child flush cannot revive a table\")\n"
        "  set other = InitHashtable()\n"
        "  call SaveInteger(other, 3, 3, 66)\n"
        "  call BJassAssert(LoadInteger(other, 3, 3) == 66, \"new table accepts writes\")\n"
        "  call BJassAssert(LoadInteger(ht, 3, 3) == 0, \"new table does not revive old handle\")\n"
        "endfunction\n"));
}

TEST(wc3_jass_flush_tables, cache_flush_retires_cache_but_mission_flush_leaves_it_live) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local gamecache c = InitGameCache(\"whole-flush-test.w3v\")\n"
        "  local gamecache other = null\n"
        "  call StoreInteger(c, \"m\", \"k\", 11)\n"
        "  call StoreInteger(c, \"n\", \"k\", 21)\n"
        "  call FlushStoredMission(c, \"m\")\n"
        "  call BJassAssert(not HaveStoredInteger(c, \"m\", \"k\"), \"mission flushed\")\n"
        "  call BJassAssert(GetStoredInteger(c, \"n\", \"k\") == 21, \"other mission kept\")\n"
        "  call StoreInteger(c, \"m\", \"k\", 55)\n"
        "  call BJassAssert(GetStoredInteger(c, \"m\", \"k\") == 55, \"mission can be reused\")\n"
        "  call FlushGameCache(c)\n"
        "  call StoreInteger(c, \"n\", \"k\", 8)\n"
        "  call BJassAssert(GetStoredInteger(c, \"n\", \"k\") == 0, \"whole flush blocks former keys\")\n"
        "  call FlushStoredMission(c, \"n\")\n"
        "  call StoreInteger(c, \"n\", \"k\", 10)\n"
        "  call BJassAssert(GetStoredInteger(c, \"n\", \"k\") == 0, \"mission flush cannot revive a cache\")\n"
        "  call BJassAssert(not HaveStoredInteger(c, \"n\", \"k\"), \"later integer has no slot\")\n"
        "  call StoreString(c, \"new\", \"text\", \"\")\n"
        "  call BJassAssert(GetStoredString(c, \"new\", \"text\") == null, \"later string reads null\")\n"
        "  call BJassAssert(not HaveStoredString(c, \"new\", \"text\"), \"later string has no slot\")\n"
        "  set other = InitGameCache(\"whole-flush-test.w3v\")\n"
        "  call StoreInteger(other, \"n\", \"k\", 66)\n"
        "  call BJassAssert(GetStoredInteger(other, \"n\", \"k\") == 66, \"new cache accepts writes\")\n"
        "  call BJassAssert(GetStoredInteger(c, \"n\", \"k\") == 0, \"new cache does not revive old handle\")\n"
        "endfunction\n"));
}

TEST(wc3_jass_flush_tables, whole_flush_state_survives_a_save) {
    cstring_t path = Test_TempPath("wc3-whole-flush-tables.sav");
    bool const loaded = run_test_jass(
        "globals\n"
        "  hashtable ht = null\n"
        "  gamecache c = null\n"
        "  hashtable liveTable = null\n"
        "  gamecache liveCache = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  set ht = InitHashtable()\n"
        "  set c = InitGameCache(\"whole-flush-save-test.w3v\")\n"
        "  call SaveInteger(ht, 1, 1, 11)\n"
        "  call StoreInteger(c, \"m\", \"k\", 11)\n"
        "  call FlushParentHashtable(ht)\n"
        "  call FlushGameCache(c)\n"
        "  set liveTable = InitHashtable()\n"
        "  set liveCache = InitGameCache(\"whole-flush-save-test.w3v\")\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(ht != null and c != null, \"retired handles survive the save\")\n"
        "  call SaveInteger(ht, 1, 1, 11)\n"
        "  call StoreInteger(c, \"m\", \"k\", 11)\n"
        "  call BJassAssert(LoadInteger(ht, 1, 1) == 0, \"restored table stays retired\")\n"
        "  call BJassAssert(GetStoredInteger(c, \"m\", \"k\") == 0, \"restored cache stays retired\")\n"
        "  call SaveInteger(liveTable, 1, 1, 22)\n"
        "  call StoreInteger(liveCache, \"m\", \"k\", 22)\n"
        "  call BJassAssert(LoadInteger(liveTable, 1, 1) == 22, \"restored empty table still writable\")\n"
        "  call BJassAssert(GetStoredInteger(liveCache, \"m\", \"k\") == 22, \"restored empty cache still writable\")\n"
        "endfunction\n");
    T_ASSERT(loaded);
    if (!loaded) return;

    bool const saved = WriteGame(path);
    T_ASSERT(saved);
    if (saved) {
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
