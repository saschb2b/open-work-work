#ifdef BZ_TESTS
#include "t_utils.h"

/* Retail Lost Temple kept the world minimum and stopped one pathing cell short of the world maximum. */
TEST(wc3_jass_position_bounds, position_clamps_both_axes_and_location_form) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function check_point takes unit u, real x, real y returns nothing\n"
        "  call BJassAssert(GetUnitX(u) == x and GetUnitY(u) == y, \"expected the measured map limit\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  call SetUnitPosition(u, 2000000.0, 2000000.0)\n"
        "  call check_point(u, 992.0, 992.0)\n"
        "  call SetUnitPosition(u, -2000000.0, 2000000.0)\n"
        "  call check_point(u, -1024.0, 992.0)\n"
        "  call SetUnitPosition(u, -2000000.0, -2000000.0)\n"
        "  call check_point(u, -1024.0, -1024.0)\n"
        "  call SetUnitPositionLoc(u, Location(2000000.0, -2000000.0))\n"
        "  call check_point(u, 992.0, -1024.0)\n"
        "  call SetUnitPosition(u, 1023.0, 1023.0)\n"
        "  call check_point(u, 992.0, 992.0)\n"
        "  call SetUnitPosition(u, -1023.0, -1023.0)\n"
        "  call check_point(u, -1023.0, -1023.0)\n"
        "  call SetUnitPosition(u, 2000000.0, 73.0)\n"
        "  call check_point(u, 992.0, 73.0)\n"
        "  call SetUnitPosition(u, -21.0, -2000000.0)\n"
        "  call check_point(u, -21.0, -1024.0)\n"
        "  call SetUnitX(u, 1000000.0)\n"
        "  call SetUnitY(u, -1000000.0)\n"
        "  call check_point(u, 1000000.0, -1000000.0)\n"
        "endfunction\n"));
}

TEST(wc3_jass_position_bounds, teleport_cancels_walk_before_region_event) {
    setup_test_world();
    level.started = level.scriptsStarted = true;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  unit mover = null\n"
        "  integer leaves = 0\n"
        "endglobals\n"
        "function on_leave takes nothing returns nothing\n"
        "  call BJassAssert(GetLeavingUnit() == mover, \"the teleported unit left\")\n"
        "  call BJassAssert(GetUnitCurrentOrder(mover) == 0, \"the leave sees the cancelled order\")\n"
        "  set leaves = leaves + 1\n"
        "endfunction\n"
        "function check_later takes nothing returns nothing\n"
        "  call BJassAssert(leaves == 1, \"one leave event ran\")\n"
        "  call BJassAssert(GetUnitX(mover) == -160.0, \"the walk did not resume after teleport\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local region r = CreateRegion()\n"
        "  local trigger t = CreateTrigger()\n"
        "  set mover = CreateUnit(Player(0), 'hfoo', 64.0, 64.0, 0.0)\n"
        "  call RegionAddRect(r, Rect(0.0, 0.0, 256.0, 256.0))\n"
        "  call TriggerRegisterLeaveRegion(t, r, null)\n"
        "  call TriggerAddAction(t, function on_leave)\n"
        "  call BJassAssert(IssuePointOrder(mover, \"move\", 560.0, 64.0), \"move accepted\")\n"
        "  call SetUnitX(mover, 80.0)\n"
        "  call SetUnitY(mover, 72.0)\n"
        "  call BJassAssert(GetUnitCurrentOrder(mover) == OrderId(\"move\"), \"raw X/Y keeps the walk\")\n"
        "  call SetUnitPosition(mover, 80.0, 72.0)\n"
        "  call BJassAssert(GetUnitCurrentOrder(mover) == 0, \"same-point position clears the walk\")\n"
        "  call BJassAssert(IssuePointOrder(mover, \"move\", 560.0, 72.0), \"second move accepted\")\n"
        "  call SetUnitPositionLoc(mover, Location(-160.0, 72.0))\n"
        "  call BJassAssert(GetUnitCurrentOrder(mover) == 0, \"position loc clears the walk\")\n"
        "endfunction\n"));
    for (int i = 0; i < 10; i++) {
        G_RunEntities();
        G_RunEvents();
        jass_runevents(level.vm);
        level.time += FRAMETIME;
    }
    jass_callbyname(level.vm, "check_later", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
}
#endif
