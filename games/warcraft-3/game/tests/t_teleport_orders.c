#ifdef BZ_TESTS
/*
 * t_teleport_orders.c - SetUnitPosition stops a unit, whatever it was doing (#3007). Measured in 1.29.2
 * (tools/parity/probes/teleport-orders.j): its "stop" event runs inside the call while the unit still stands at its old
 * place, and GetUnitCurrentOrder reads 0 after. SetUnitX and SetUnitY leave the order alone; a paused or a dead unit
 * gets no stop. Ours ended a move only, without an event, so a wave on an attack-move walked back after a teleport.
 */
#include "t_utils.h"
#include "../skills/s_skills.h"

bool check_jass(cstring_t func);

/* Nine Footmen 200 apart: the first does nothing, the others get the orders below; all are set 96 north. The tenth is
 * followed, then killed. */
static cstring_t const tpo_jass =
    "globals\n"
    " unit array u\n"
    " string log = \"\"\n"
    " integer stops = 0\n"
    "endglobals\n"
    "function Ordered takes nothing returns nothing\n"
    " if GetIssuedOrderId() == 851972 then\n"
    "  set stops = stops + 1\n"
    " endif\n"
    " set log = log + I2S(GetIssuedOrderId()) + \":\" + I2S(GetUnitCurrentOrder(GetTriggerUnit())) + \"@\" + I2S(R2I(GetUnitY(GetTriggerUnit()))) + \" \"\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    " local trigger t = CreateTrigger()\n"
    " local integer i = 0\n"
    " loop\n"
    "  exitwhen i > 8\n"
    "  set u[i] = CreateUnit(Player(0), 'hfoo', -800.0 + 200.0 * I2R(i), -400.0, 90.0)\n"
    "  set i = i + 1\n"
    " endloop\n"
    " set u[9] = CreateUnit(Player(0), 'hfoo', 0.0, 800.0, 90.0)\n"
    " call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
    " call TriggerAddAction(t, function Ordered)\n"
    "endfunction\n"
    "function Orders takes nothing returns nothing\n"
    " call IssuePointOrder(u[1], \"move\", -600.0, 900.0)\n"
    " call IssuePointOrder(u[2], \"smart\", -400.0, 900.0)\n"
    " call IssuePointOrder(u[3], \"attack\", -200.0, 900.0)\n"
    " call IssuePointOrder(u[4], \"patrol\", 0.0, 700.0)\n"
    " call IssueTargetOrder(u[5], \"smart\", u[9])\n"
    " call IssueImmediateOrder(u[6], \"holdposition\")\n"
    " call IssuePointOrder(u[7], \"attack\", 600.0, 900.0)\n"
    " call IssuePointOrder(u[8], \"attack\", 800.0, 900.0)\n"
    " call PauseUnit(u[8], true)\n"
    " set log = \"\"\n"
    " set stops = 0\n"
    "endfunction\n"
    "function Set takes nothing returns nothing\n"
    " local integer i = 0\n"
    " local integer y\n"
    " local location p\n"
    " loop\n"
    "  exitwhen i > 6\n"
    "  set log = \"\"\n"
    "  set y = R2I(GetUnitY(u[i]))\n"
    "  if i == 2 then\n"
    "   set p = Location(GetUnitX(u[i]), GetUnitY(u[i]) + 96.0)\n"
    "   call SetUnitPositionLoc(u[i], p)\n"
    "   call RemoveLocation(p)\n"
    "  else\n"
    "   call SetUnitPosition(u[i], GetUnitX(u[i]), GetUnitY(u[i]) + 96.0)\n"
    "  endif\n"
    "  call BJassAssert(log == \"851972:851972@\" + I2S(y) + \" \", I2S(i) + \" stops where it was: [\" + log + \"]\")\n"
    "  call BJassAssert(GetUnitCurrentOrder(u[i]) == 0, I2S(i) + \" has no order left\")\n"
    "  call BJassAssert(R2I(GetUnitY(u[i])) > y + 60, I2S(i) + \" was moved\")\n"
    "  set i = i + 1\n"
    " endloop\n"
    " set log = \"\"\n"
    " call SetUnitX(u[7], GetUnitX(u[7]))\n"
    " call SetUnitY(u[7], GetUnitY(u[7]) + 96.0)\n"
    " call SetUnitPosition(u[8], GetUnitX(u[8]), GetUnitY(u[8]) + 96.0)\n"
    " call BJassAssert(log == \"\", \"no stop for SetUnitX/Y and a paused unit: [\" + log + \"]\")\n"
    " call BJassAssert(GetUnitCurrentOrder(u[7]) == 851983, \"SetUnitX/Y keep the order\")\n"
    " call PauseUnit(u[8], false)\n"
    " call KillUnit(u[9])\n"
    " set log = \"\"\n"
    " call SetUnitPosition(u[9], 100.0, 800.0)\n"
    " call BJassAssert(log == \"\", \"no stop for a dead unit: [\" + log + \"]\")\n"
    "endfunction\n"
    "function Remove takes nothing returns nothing\n"
    " call RemoveUnit(GetTriggerUnit())\n"
    "endfunction\n"
    "function SetRemoved takes nothing returns nothing\n"
    " local trigger t = CreateTrigger()\n"
    " call TriggerRegisterUnitEvent(t, u[0], EVENT_UNIT_ISSUED_ORDER)\n"
    " call TriggerAddAction(t, function Remove)\n"
    " call SetUnitPosition(u[0], 0.0, 0.0)\n"
    " call BJassAssert(R2I(GetUnitY(u[0])) == -400, \"its own stop's trigger removed it, so it stays put\")\n"
    "endfunction\n";

static void tpo_run(uint32_t frames) {
    FOR_LOOP(frame, frames) {
        level.time += FRAMETIME;
        globals.RunFrame();
        CM_ProcessPathJobs(65536);
    }
}

static void tpo_start(void) {
    setup_test_world();
    level.started = level.scriptsStarted = true;
    T_ASSERT(run_test_jass(tpo_jass));
    tpo_run(2);
    T_ASSERT(check_jass("Orders"));
    tpo_run(5);
}

TEST(wc3_teleport_orders, set_unit_position_stops_the_unit_whatever_it_did) {
    tpo_start();
    T_ASSERT(check_jass("Set"));
    float y[7];
    uint32_t n = 0;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o') && n < 7) y[n++] = ent->s.origin2.y;
    tpo_run(10);
    n = 0;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o') && n < 7) {
        T_FEQ(ent->s.origin2.y, y[n], 1.0f); /* none walks on */
        n++;
    }
    T_EQ(n, 7);
}

/* The place to go back to after a fight is the one the unit was set to, not where it came from (teleport-guard.j). */
TEST(wc3_teleport_orders, a_set_unit_guards_its_new_place) {
    tpo_start();
    T_ASSERT(check_jass("Set"));
    uint32_t n = 0;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o') && n < 7) {
        T_ASSERT(ent->orders && ent->orders->guard_state == GUARD_NONE);
        S_UnitAbilityEvent(ent, A_AUTO_COMBAT_START);
        T_ASSERT(ent->orders->guard_state == GUARD_COMBAT);
        T_FEQ(ent->orders->guard_position.y, ent->s.origin2.y, 0.5f);
        n++;
    }
    T_EQ(n, 7);
}

TEST(wc3_teleport_orders, the_stops_trigger_may_remove_the_unit) {
    tpo_start();
    T_ASSERT(check_jass("SetRemoved"));
    tpo_run(3);
}
#endif
