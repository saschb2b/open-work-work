/* The frame can drain several orders for one unit together. Each action needs its own accepted order (#981). */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

static void check_orders(bool save) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  string orders = \"\"\n"
        "  unit ally = null\n"
        "endglobals\n"
        "function Record takes nothing returns nothing\n"
        "  set orders = orders + \" \" + OrderId2String(GetIssuedOrderId())\n"
        "  if GetOrderTargetUnit() == ally and GetOrderTarget() == ally then\n"
        "    set orders = orders + \"-ally\"\n"
        "  endif\n"
        "  if GetOrderPointX() == 128.0 and GetOrderPointY() == 64.0 then\n"
        "    set orders = orders + \"-\" + I2S(R2I(GetLocationY(GetOrderPointLoc())))\n"
        "  endif\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(orders == \" move-ally move-64 stop holdposition\", orders)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(0), 'hfoo', 0., 0., 0.)\n"
        "  local trigger t = CreateTrigger()\n"
        "  set ally = CreateUnit(Player(0), 'hfoo', 512., 0., 0.)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
        "  call TriggerAddAction(t, function Record)\n"
        "  call BJassAssert(IssueTargetOrder(u, \"move\", ally), \"follow\")\n"
        "  call IssuePointOrder(u, \"move\", 128., 64.)\n"
        "  call IssueImmediateOrder(u, \"stop\")\n"
        "  call IssueImmediateOrder(u, \"holdposition\")\n"
        "endfunction\n"));
    if (save) {
        cstring_t file = Test_TempPath("wc3-issued-order.bin");
        T_ASSERT(WriteGame(file));
        T_ASSERT(ReadGame(file));
        remove(file);
    }
    G_RunEvents();
    jass_runevents(level.vm);
    jass_callbyname(level.vm, "Verify", true);
    jass_runevents(level.vm);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "Order trace: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_event_issued_order, each_order_has_its_own_responses) { check_orders(false); }
TEST(wc3_event_issued_order, pending_orders_survive_a_save) { check_orders(true); }
#endif
