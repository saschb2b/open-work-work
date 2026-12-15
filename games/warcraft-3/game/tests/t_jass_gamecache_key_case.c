#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_jass_gamecache_key_case, mission_and_key_case_share_a_slot) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local gamecache c = InitGameCache(\"key-case-test.w3v\")\n"
        "  call StoreInteger(c, \"Mix\", \"KeY\", 2)\n"
        "  call BJassAssert(GetStoredInteger(c, \"Mix\", \"KeY\") == 2, \"same spelling\")\n"
        "  call BJassAssert(GetStoredInteger(c, \"mix\", \"KeY\") == 2, \"mission case\")\n"
        "  call BJassAssert(GetStoredInteger(c, \"Mix\", \"key\") == 2, \"key case\")\n"
        "  call BJassAssert(GetStoredInteger(c, \"mix\", \"key\") == 2, \"lowercase\")\n"
        "  call BJassAssert(GetStoredInteger(c, \"MIX\", \"KEY\") == 2, \"uppercase\")\n"
        "  call BJassAssert(HaveStoredInteger(c, \"MIX\", \"KEY\"), \"case insensitive presence\")\n"
        "  call StoreInteger(c, \"MIX\", \"KEY\", 3)\n"
        "  call BJassAssert(GetStoredInteger(c, \"Mix\", \"KeY\") == 3, \"case insensitive replacement\")\n"
        "endfunction\n"));
}

TEST(wc3_jass_gamecache_key_case, scoped_flush_respects_key_type_and_mission) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local gamecache c = InitGameCache(\"key-case-flush-test.w3v\")\n"
        "  call StoreInteger(c, \"Mix\", \"KeY\", 2)\n"
        "  call StoreInteger(c, \"Mix\", \"Other\", 5)\n"
        "  call StoreInteger(c, \"Else\", \"KeY\", 7)\n"
        "  call StoreString(c, \"Mix\", \"KeY\", \"\")\n"
        "  call FlushStoredInteger(c, \"mix\", \"key\")\n"
        "  call BJassAssert(not HaveStoredInteger(c, \"Mix\", \"KeY\"), \"flush finds the case alias\")\n"
        "  call BJassAssert(HaveStoredString(c, \"MIX\", \"KEY\"), \"flush keeps another type\")\n"
        "  call BJassAssert(GetStoredString(c, \"mix\", \"key\") == \"\", \"preserve the empty string\")\n"
        "  call BJassAssert(GetStoredInteger(c, \"Mix\", \"Other\") == 5, \"flush keeps neighboring key\")\n"
        "  call FlushStoredMission(c, \"mIX\")\n"
        "  call BJassAssert(GetStoredString(c, \"Mix\", \"KeY\") == null, \"mission flush removed the string\")\n"
        "  call BJassAssert(not HaveStoredInteger(c, \"Mix\", \"Other\"), \"mission flush removed other keys\")\n"
        "  call BJassAssert(GetStoredInteger(c, \"Else\", \"KeY\") == 7, \"mission flush keeps other missions\")\n"
        "  call StoreInteger(c, \"Mix\", \"Key\", 8)\n"
        "  call BJassAssert(GetStoredInteger(c, \"MIX\", \"KEY\") == 8, \"mission is reusable\")\n"
        "endfunction\n"));
}
#endif
