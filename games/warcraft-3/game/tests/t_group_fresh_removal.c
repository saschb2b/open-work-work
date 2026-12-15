#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_group_fresh_removal, owner_and_type_queries_change_at_retirement) {
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "globals\n"
        "  unit pending = null\n"
        "  group found = null\n"
        "endglobals\n"
        "function Match takes nothing returns boolean\n"
        "  return GetFilterUnit() == pending\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set found = CreateGroup()\n"
        "  set pending = CreateUnit(Player(1), 'hfoo', 100., 100., 0.)\n"
        "  call RemoveUnit(pending)\n"
        "  call GroupEnumUnitsOfPlayer(found, Player(1), Condition(function Match))\n"
        "  call BJassAssert(FirstOfGroup(found) == pending, \"owner filter missed pending unit\")\n"
        "  call GroupEnumUnitsOfType(found, \"footman\", null)\n"
        "  call BJassAssert(IsUnitInGroup(pending, found), \"type query missed pending unit\")\n"
        "endfunction\n"
        "function AfterFrame takes nothing returns nothing\n"
        "  call GroupEnumUnitsOfPlayer(found, Player(1), null)\n"
        "  call BJassAssert(BlzGroupGetSize(found) == 0, \"owner query retained retired unit\")\n"
        "  call GroupEnumUnitsOfType(found, \"footman\", null)\n"
        "  call BJassAssert(BlzGroupGetSize(found) == 0, \"type query retained retired unit\")\n"
        "endfunction\n"));
    if (jass_rterror_pending(level.vm)) return;
    level.started = level.scriptsStarted = true;
    globals.RunFrame();
    jass_callbyname(level.vm, "AfterFrame", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}
#endif
