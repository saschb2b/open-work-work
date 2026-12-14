/* Both scopes must expose the same item as the generic order widget (#997). */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

TEST(wc3_order_target_item, smart_item_and_unit_targets) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  item claws = null\n"
        "  unit ally = null\n"
        "  string playerHits = \"\"\n"
        "  string unitHits = \"\"\n"
        "  boolean pickup = false\n"
        "endglobals\n"
        "function Record takes nothing returns nothing\n"
        "  local string hit = \"?\"\n"
        "  if GetTriggerEventId() == EVENT_PLAYER_UNIT_PICKUP_ITEM then\n"
        "    set pickup = GetManipulatedItem() == claws and GetOrderTargetItem() == null\n"
        "    return\n"
        "  endif\n"
        "  call BJassAssert(GetIssuedOrderId() == OrderId(\"smart\"), \"smart id\")\n"
        "  if GetOrderTarget() == claws and GetOrderTargetItem() == claws then\n"
        "    set hit = \"item\"\n"
        "  elseif GetOrderTarget() == ally and GetOrderTargetItem() == null then\n"
        "    set hit = \"unit\"\n"
        "  endif\n"
        "  if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER then\n"
        "    set playerHits = playerHits + hit\n"
        "  else\n"
        "    set unitHits = unitHits + hit\n"
        "  endif\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(pickup, \"pickup is not an order\")\n"
        "  call BJassAssert(playerHits == \"itemunit\" and unitHits == \"itemunit\", playerHits + \"/\" + unitHits)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(0), 'Hpal', 0., 0., 0.)\n"
        "  local trigger t = CreateTrigger()\n"
        "  set claws = CreateItem('ratf', 512., 0.)\n"
        "  set ally = CreateUnit(Player(0), 'hfoo', 0., 512., 0.)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)\n"
        "  call TriggerRegisterUnitEvent(t, u, ConvertUnitEvent(77))\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_PICKUP_ITEM, null)\n"
        "  call TriggerAddAction(t, function Record)\n"
        "  call BJassAssert(IssueTargetOrder(u, \"smart\", claws), \"pickup\")\n"
        "  call BJassAssert(IssueTargetOrder(u, \"smart\", ally), \"follow\")\n"
        "  call BJassAssert(UnitAddItem(u, claws), \"add item\")\n"
        "endfunction\n"));
    G_RunEvents();
    jass_runevents(level.vm);
    jass_callbyname(level.vm, "Verify", true);
    jass_runevents(level.vm);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "Order targets: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}
#endif
