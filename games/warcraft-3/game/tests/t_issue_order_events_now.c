/* #1274. 1.29.2 runs a script order's ISSUED_ORDER triggers before the Issue* or Group* native returns: the
 * issue-order-events probe (Lost Temple) logged each order's trigger between the line before the call and the line
 * after it, for IssueImmediateOrder(ById), IssuePointOrder(ById, Loc), IssueTargetOrder and the three Group orders.
 * Ours queued the events for the frame's pass, so the script's following lines ran first. The fixture's units cannot
 * attack, so the target orders here are a Paladin's smart follow of a Footman (t_order_target_item.c) and, as 1.29.2 refuses
 * a group that smart (#3037), its group's move on him; retail's probe attacked. */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);

static void ioen_call(cstring_t name) {
    jass_callbyname(level.vm, name, true);
    jass_runevents(level.vm);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "issue order events now: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_issue_order_events_now, script_order_triggers_run_inside_the_native) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  string log = \"\"\n"
        "  boolean on = false\n"
        "  unit foot = null\n"
        "  unit foe = null\n"
        "  group g = null\n"
        "endglobals\n"
        "function Record takes nothing returns nothing\n"
        "  if on then\n"
        "    set log = log + I2S(GetIssuedOrderId()) + \" \"\n"
        "  endif\n"
        "endfunction\n"
        "function Back takes boolean ok returns nothing\n"
        "  if not ok then\n"
        "    set log = log + \"refused \"\n"
        "  endif\n"
        "  set log = log + \"| \"\n"
        "endfunction\n"
        "function Orders takes nothing returns nothing\n"
        "  set on = true\n"
        "  call Back(IssueImmediateOrder(foot, \"stop\"))\n"
        "  call Back(IssueImmediateOrderById(foot, 851993))\n"
        "  call Back(IssuePointOrder(foot, \"move\", -200., -200.))\n"
        "  call Back(IssuePointOrderById(foot, 851986, -300., -200.))\n"
        "  call Back(IssuePointOrderLoc(foot, \"move\", Location(-400., -200.)))\n"
        "  call Back(IssueTargetOrder(foot, \"smart\", foe))\n"
        "  call Back(GroupImmediateOrder(g, \"stop\"))\n"
        "  call Back(GroupPointOrder(g, \"move\", -200., -300.))\n"
        "  call Back(GroupTargetOrder(g, \"move\", foe))\n"
        "endfunction\n"
        "function Check takes nothing returns nothing\n"
        "  local string want = \"851972 | 851993 | 851986 | 851986 | 851986 | 851971 | 851972 | 851986 | 851986 | \"\n"
        "  call BJassAssert(log == want, \"[\" + log + \"]\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  set foot = CreateUnit(Player(0), 'Hpal', -100., -100., 270.)\n"
        "  set foe = CreateUnit(Player(0), 'hfoo', -100., 412., 90.)\n"
        "  set g = CreateGroup()\n"
        "  call GroupAddUnit(g, foot)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)\n"
        "  call TriggerAddAction(t, function Record)\n"
        "endfunction\n"));
    G_RunEvents();
    jass_runevents(level.vm);
    ioen_call("Orders");
    ioen_call("Check");
    reset_entities();
}
#endif
