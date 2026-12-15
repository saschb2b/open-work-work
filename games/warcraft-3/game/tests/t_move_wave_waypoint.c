#ifdef BZ_TESTS
#include "t_utils.h"

/* Runners share one waypoint. A region trigger gives each its next order as it turns the corner. */
static void wave_corner(bool recycle) {
    setup_test_world();
    level.started = level.scriptsStarted = true;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer turns = 0\n"
        "  integer orders = 0\n"
        "endglobals\n"
        "function Record takes nothing returns nothing\n"
        "  set orders = orders + 1\n"
        "endfunction\n"
        "function Turn takes nothing returns nothing\n"
        "  set turns = turns + 1\n"
        "  call IssuePointOrder(GetEnteringUnit(), \"move\", 600., 700.)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  local region r = CreateRegion()\n"
        "  local unit u = CreateUnit(Player(0), 'hfoo', 32., -320., 0.)\n"
        "  call SetUnitPathing(u, false)\n"
        "  call RegionAddRect(r, Rect(500., -512., 864., -128.))\n"
        "  call TriggerRegisterEnterRegion(t, r, null)\n"
        "  call TriggerAddAction(t, function Turn)\n"
        "  set t = CreateTrigger()\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
        "  call TriggerAddAction(t, function Record)\n"
        "  call IssuePointOrder(u, \"move\", 700., -320.)\n"
        "  call IssuePointOrder(CreateUnit(Player(0), 'hfoo', -224., -320., 0.), \"smart\", 700., -320.)\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(turns == 2, \"turns \" + I2S(turns))\n"
        "  call BJassAssert(orders == 4, \"orders \" + I2S(orders))\n"
        "endfunction\n"));
    FOR_LOOP(i, 5) globals.RunFrame();
    edict_t *goal = NULL;
    FILTER_EDICTS(u, u->inuse && u->class_id == MAKEFOURCC('h','f','o','o')) {
        T_ASSERT(u->s.origin2.x < 500);
        T_EQ(G_GetCurrentOrderId(u), G_OrderId(G_UnitHasFlag(u, UNIT_FLAG_NO_PATHING) ? "move" : "smart"));
        if (goal) T_EQ(goal, u->goalentity);
        goal = u->goalentity;
    }
    T_NOT_NULL(goal);
    if (!goal) return;
    if (recycle) {
        FOR_LOOP(i, MAX_WAYPOINTS) Waypoint_add(&MAKE(vec2_t, -700, 500));
        T_FEQ(goal->s.origin2.x, -700, 0.01f);
    }
    FOR_LOOP(i, 100) globals.RunFrame();
    jass_callbyname(level.vm, "Verify", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    FILTER_EDICTS(u, u->inuse && u->class_id == MAKEFOURCC('h','f','o','o'))
        T_ASSERT(u->s.origin2.y > 500);
}

TEST(wc3_move_wave, shared_corner) { wave_corner(false); }
TEST(wc3_move_wave, recycled_corner) { wave_corner(true); }
#endif
