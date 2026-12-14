/* A Hero sent by Smart to a ground item walks to it and picks it up, raising no order event beyond the Smart one
 * (#997). Measured in 1.29.2 on Lost Temple (build/retail/order-ends.txt): IssueTargetOrder(hero, "smart", potion)
 * 512 away returned true; the player's issued-target-order event and the hero's unit event 77 each ran once with
 * GetIssuedOrderId 851971 (smart), GetOrderTarget the item and GetOrderTargetUnit null; the pickup came 1.16 s later
 * with no order event between. */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

#define SI_FRAMES 40 // frames; 4 s, past the 1.16 s retail's Paladin needed to reach an item 512 away

TEST(wc3_smart_item_walk, the_walk_to_the_item_raises_no_order) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  item potion = null\n"
        "  string log = \"\"\n"
        "endglobals\n"
        "function Yes takes boolean b returns string\n"
        "  if b then\n"
        "    return \"1\"\n"
        "  endif\n"
        "  return \"0\"\n"
        "endfunction\n"
        "function Record takes nothing returns nothing\n"
        "  if GetTriggerEventId() == EVENT_PLAYER_UNIT_PICKUP_ITEM then\n"
        "    set log = log + \"pickup\" + Yes(GetManipulatedItem() == potion) + \" \"\n"
        "    return\n"
        "  endif\n"
        "  set log = log + I2S(GetIssuedOrderId()) + \":\" + Yes(GetOrderTargetUnit() == null) + \" \"\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(log == \"851971:1 851971:1 pickup1 \", \"[\" + log + \"]\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(0), 'Hpal', 0., 0., 0.)\n"
        "  local trigger t = CreateTrigger()\n"
        "  set potion = CreateItem('phea', 512., 0.)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)\n"
        "  call TriggerRegisterUnitEvent(t, u, ConvertUnitEvent(77))\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_PICKUP_ITEM, null)\n"
        "  call TriggerAddAction(t, function Record)\n"
        "  call BJassAssert(IssueTargetOrder(u, \"smart\", potion), \"smart\")\n"
        "endfunction\n"));
    G_RunEvents();
    jass_runevents(level.vm);
    level.started = level.scriptsStarted = true;
    FOR_LOOP(i, SI_FRAMES) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
    G_RunEvents();
    jass_runevents(level.vm);
    jass_callbyname(level.vm, "Verify", true);
    jass_runevents(level.vm);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "Smart walk: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}
#endif
