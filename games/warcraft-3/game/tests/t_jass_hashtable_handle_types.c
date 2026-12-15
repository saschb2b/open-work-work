#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_jass_hashtable_handle_types, wrong_type_returns_null_without_removing_the_slot) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local hashtable ht = InitHashtable()\n"
        "  local timer t = CreateTimer()\n"
        "  local location p = Location(3.0, 4.0)\n"
        "  local trigger tr = CreateTrigger()\n"
        "  call SaveTimerHandle(ht, 1, 2, t)\n"
        "  call SaveLocationHandle(ht, 1, 3, p)\n"
        "  call SaveTriggerHandle(ht, 1, 4, tr)\n"
        "  call BJassAssert(LoadTimerHandle(ht, 1, 2) == t, \"timer identity\")\n"
        "  call BJassAssert(LoadLocationHandle(ht, 1, 3) == p, \"location identity\")\n"
        "  call BJassAssert(LoadTriggerHandle(ht, 1, 4) == tr, \"trigger identity\")\n"
        "  call BJassAssert(LoadTimerHandle(ht, 2, 2) == null, \"missing timer\")\n"
        "  call BJassAssert(LoadLocationHandle(ht, 1, 2) == null, \"timer cannot load as location\")\n"
        "  call BJassAssert(LoadTriggerHandle(ht, 1, 2) == null, \"timer cannot load as trigger\")\n"
        "  call BJassAssert(HaveSavedHandle(ht, 1, 2), \"mismatch keeps the handle slot\")\n"
        "endfunction\n"));
}

TEST(wc3_jass_hashtable_handle_types, save_round_trip_preserves_types_and_subtypes) {
    cstring_t path = Test_TempPath("wc3-hashtable-handle-types.sav");
    bool const loaded = run_test_jass(
        "globals\n"
        "  hashtable ht = null\n"
        "  timer t = null\n"
        "  trigger tr = null\n"
        "  unit u = null\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  set ht = InitHashtable()\n"
        "  set t = CreateTimer()\n"
        "  set tr = CreateTrigger()\n"
        "  set u = CreateUnit(Player(0), 'hpea', 0.0, 0.0, 0.0)\n"
        "  call SaveTimerHandle(ht, 1, 2, t)\n"
        "  call SaveTriggerHandle(ht, 1, 3, tr)\n"
        "  call SaveUnitHandle(ht, 1, 4, u)\n"
        "  call SaveWidgetHandle(ht, 1, 5, u)\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(t != null and LoadTimerHandle(ht, 1, 2) == t, \"restored timer\")\n"
        "  call BJassAssert(tr != null and LoadTriggerHandle(ht, 1, 3) == tr, \"restored trigger\")\n"
        "  call BJassAssert(u != null and LoadWidgetHandle(ht, 1, 4) == u, \"unit is a widget\")\n"
        "  call BJassAssert(LoadUnitHandle(ht, 1, 5) == u, \"saved widget retains its unit type\")\n"
        "  call BJassAssert(LoadTriggerHandle(ht, 1, 2) == null, \"restored timer is not a trigger\")\n"
        "  call BJassAssert(LoadItemHandle(ht, 1, 5) == null, \"restored unit is not an item\")\n"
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
