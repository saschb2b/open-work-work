/* #1532. 1.29.2's IssuePointOrder(u, "smart", x, y) at a ground point returns false, yet the unit takes the order:
 * EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER fires with smart and its current order is smart (tools/parity/probes/
 * order-returns.j, and morph-order-wait.j's control Demon Hunters, which walked there). "move" to the same point, and
 * smart at an enemy, an ally or an item, return true. The engine returned true for smart at a point. */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);

static void spor_call(cstring_t name) {
    jass_callbyname(level.vm, name, true);
    jass_runevents(level.vm);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "smart point order result: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_smart_point_order_result, smart_at_a_point_is_false_and_still_taken) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  string log = \"\"\n"
        "  unit pal = null\n"
        "  unit foot = null\n"
        "endglobals\n"
        "function Record takes nothing returns nothing\n"
        "  set log = log + I2S(GetIssuedOrderId()) + \" \"\n"
        "endfunction\n"
        "function Back takes boolean ok returns nothing\n"
        "  if ok then\n"
        "    set log = log + \"1 \"\n"
        "  else\n"
        "    set log = log + \"0 \"\n"
        "  endif\n"
        "  set log = log + I2S(GetUnitCurrentOrder(pal)) + \" | \"\n"
        "endfunction\n"
        "function Orders takes nothing returns nothing\n"
        "  call Back(IssuePointOrder(pal, \"smart\", -100., -400.))\n"
        "  call Back(IssuePointOrderById(pal, 851971, -100., -500.))\n"
        "  call Back(IssuePointOrderLoc(pal, \"smart\", Location(-100., -600.)))\n"
        "  call Back(IssuePointOrderByIdLoc(pal, 851971, Location(-100., -700.)))\n"
        "  call Back(IssuePointOrder(pal, \"move\", -100., -400.))\n"
        "  call Back(IssueTargetOrder(pal, \"smart\", foot))\n"
        "endfunction\n"
        "function Check takes nothing returns nothing\n"
        "  local string want = \"851971 0 851971 | 851971 0 851971 | 851971 0 851971 | 851971 0 851971 | \"\n"
        "  set want = want + \"851986 1 851986 | 851971 1 851971 | \"\n"
        "  call BJassAssert(log == want, \"[\" + log + \"]\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  set pal = CreateUnit(Player(0), 'Hpal', -100., -100., 270.)\n"
        "  set foot = CreateUnit(Player(0), 'hfoo', -100., 412., 90.)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)\n"
        "  call TriggerAddAction(t, function Record)\n"
        "endfunction\n"));
    G_RunEvents();
    jass_runevents(level.vm);
    spor_call("Orders");
    spor_call("Check");
    reset_entities();
}
#endif
