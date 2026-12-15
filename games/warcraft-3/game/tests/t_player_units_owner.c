#ifdef BZ_TESTS
#include "t_utils.h"

/* The bulk call returns to the script without transferring units in the Lost Temple controls (#2020). */
TEST(wc3_player_units_owner, keeps_owners_groups_and_events_until_direct_transfer) {
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "globals\n"
        "  integer changes = 0\n"
        "endglobals\n"
        "function Changed takes nothing returns nothing\n"
        "  set changes = changes + 1\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  local unit a = CreateUnit(Player(1),'hfoo',0.,0.,0.)\n"
        "  local unit b = CreateUnit(Player(1),'hbar',500.,0.,0.)\n"
        "  local unit c = CreateUnit(Player(PLAYER_NEUTRAL_PASSIVE),'hfoo',800.,0.,0.)\n"
        "  local group g = CreateGroup()\n"
        "  call TriggerRegisterUnitEvent(t,a,EVENT_UNIT_CHANGE_OWNER)\n"
        "  call TriggerRegisterUnitEvent(t,b,EVENT_UNIT_CHANGE_OWNER)\n"
        "  call TriggerRegisterUnitEvent(t,c,EVENT_UNIT_CHANGE_OWNER)\n"
        "  call TriggerAddAction(t,function Changed)\n"
        "  call SetPlayerUnitsOwner(Player(1),0)\n"
        "  call SetPlayerUnitsOwner(Player(PLAYER_NEUTRAL_PASSIVE),0)\n"
        "  call BJassAssert(GetOwningPlayer(a) == Player(1) and GetOwningPlayer(b) == Player(1), \"player units\")\n"
        "  call BJassAssert(GetOwningPlayer(c) == Player(PLAYER_NEUTRAL_PASSIVE), \"neutral unit\")\n"
        "  call GroupEnumUnitsOfPlayer(g,Player(0),null)\n"
        "  call BJassAssert(not IsUnitInGroup(a,g) and not IsUnitInGroup(b,g) and not IsUnitInGroup(c,g), \"group\")\n"
        "  call BJassAssert(changes == 0, \"bulk event\")\n"
        "  call SetUnitOwner(a,Player(0),true)\n"
        "  call GroupEnumUnitsOfPlayer(g,Player(0),null)\n"
        "  call BJassAssert(IsUnitInGroup(a,g) and changes == 1, \"direct transfer\")\n"
        "endfunction\n"));
}
#endif
