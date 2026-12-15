#ifdef BZ_TESTS
#include "t_utils.h"
#include "../g_save.h"

TEST(wc3_jass_texttag_ids, public_ids_count_down_independently_of_agent_handles) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function TagId takes handle h returns integer\n"
        "  return GetHandleId(h)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local timer anchor = CreateTimer()\n"
        "  local texttag array tags\n"
        "  local integer i = 0\n"
        "  loop\n"
        "    exitwhen i == 100\n"
        "    set tags[i] = CreateTextTag()\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "  loop\n"
        "    set i = i - 1\n"
        "    call BJassAssert(TagId(tags[i]) == 99 - i, \"reverse lookup\")\n"
        "    exitwhen i == 0\n"
        "  endloop\n"
        "  call BJassAssert(TagId(CreateTextTag()) == 0, \"exhausted pool\")\n"
        "  call DestroyTextTag(tags[27])\n"
        "  call BJassAssert(TagId(CreateTextTag()) == 72, \"reuse only free slot\")\n"
        "  call BJassAssert(TagId(CreateTimer()) == TagId(anchor) + 1, \"agent sequence\")\n"
        "endfunction\n"));
}

TEST(wc3_jass_texttag_ids, public_ids_survive_slot_restore_and_hashtable_aliases) {
    cstring_t const path = Test_TempPath("wc3-tag-ids.sav");
    bool const ready = run_test_jass(
        "globals\n"
        "  hashtable ht = null\n"
        "  texttag tag = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  set ht = InitHashtable()\n"
        "  set tag = CreateTextTag()\n"
        "  call SaveTextTagHandle(ht, 1, 0, tag)\n"
        "  call SaveInteger(ht, GetHandleId(tag), 1, 117)\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  local texttag alias = LoadTextTagHandle(ht, 1, 0)\n"
        "  call BJassAssert(tag == alias and GetHandleId(alias) == 99, \"restored tag\")\n"
        "  call BJassAssert(LoadInteger(ht, GetHandleId(tag), 1) == 117, \"saved key\")\n"
        "  call BJassAssert(GetHandleId(CreateTextTag()) == 98, \"next free tag\")\n"
        "endfunction\n");
    T_ASSERT(ready);
    if (!ready) return;
    bool const loaded = WriteGame(path) && ReadGame(path);
    T_ASSERT(loaded);
    if (loaded) {
        jass_callbyname(level.vm, "Verify", false);
        T_STREQ(jass_rterror_pending(level.vm) ? jass_rterror_message(level.vm) : "", "");
    }
    remove(path);
}
#endif
