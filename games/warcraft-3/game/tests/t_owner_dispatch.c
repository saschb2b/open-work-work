#ifdef BZ_TESTS
#include "t_utils.h"

/* #2020's direct transfer control observes the callback before SetUnitOwner returns. */
TEST(wc3_owner_dispatch, direct_transfer_runs_once_inline) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer changes = 0\n"
        "endglobals\n"
        "function Changed takes nothing returns nothing\n"
        "  call BJassAssert(GetChangingUnitPrevOwner() == Player(0), \"previous owner\")\n"
        "  call BJassAssert(GetOwningPlayer(GetChangingUnit()) == Player(1), \"current owner\")\n"
        "  set changes = changes + 1\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(changes == 1, \"exactly one owner event\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerRegisterUnitEvent(t, u, ConvertUnitEvent(290))\n"
        "  call TriggerAddAction(t, function Changed)\n"
        "  call SetUnitOwner(u, Player(1), true)\n"
        "  call Verify()\n"
        "  call SetUnitOwner(u, Player(1), false)\n"
        "endfunction\n"));
    G_RunEvents();
    jass_runevents(level.vm);
    jass_callbyname(level.vm, "Verify", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}
#endif
