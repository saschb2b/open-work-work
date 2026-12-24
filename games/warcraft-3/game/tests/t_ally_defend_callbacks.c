#ifdef BZ_TESTS
#include "t_home_army_fixture.h"

/* #1783. A hit on an ally's Farm sends the computer's home army off before the damage is dealt, and once for two hits in
 * one frame: a trigger on the order sees the Farm whole, and one that removes it takes the hit away. */
static char const defend_callbacks[] =
    "globals\n"
    "  integer points = 0\n"
    "  integer damage = 0\n"
    "  unit removeOnOrder = null\n"
    "endglobals\n"
    "function redirect takes nothing returns nothing\n"
    "  call BJassAssert(GetIssuedOrderId() == 851988, \"AImove\")\n"
    "  call BJassAssert(GetUnitCurrentOrder(GetTriggerUnit()) == 851988, \"current during redirect\")\n"
    "  call BJassAssert(GetOrderPointX() == 300.0 and GetOrderPointY() == 0.0, \"hitter position\")\n"
    "  set points = points + 1\n"
    "  if removeOnOrder != null and points == 1 then\n"
    "    call RemoveUnit(removeOnOrder)\n"
    "  endif\n"
    "endfunction\n"
    "function damaged takes nothing returns nothing\n"
    "  set damage = damage + 1\n"
    "  call BJassAssert(points == 2, \"both redirects precede damage\")\n"
    "endfunction\n"
    "function watch takes unit guard, unit farm, boolean removeFarm returns nothing\n"
    "  local trigger orders = CreateTrigger()\n"
    "  local trigger hits = CreateTrigger()\n"
    "  if removeFarm then\n"
    "    set removeOnOrder = farm\n"
    "  endif\n"
    "  call TriggerRegisterUnitEvent(orders, guard, ConvertUnitEvent(76))\n"
    "  call TriggerRegisterPlayerUnitEvent(orders, Player(2), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
    "  call TriggerAddAction(orders, function redirect)\n"
    "  call TriggerRegisterUnitEvent(hits, farm, EVENT_UNIT_DAMAGED)\n"
    "  call TriggerAddAction(hits, function damaged)\n"
    "endfunction\n"
    "function check takes integer expected returns boolean\n"
    "  return damage == expected and points == 2\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "endfunction\n";

static void defend_callback_hit(bool remove_farm) {
    hom_world(1, true);
    hom_ally(true);
    level.bots[CAPT_BOT].flags |= BOT_DEFEND_PLAYER;
    T_ASSERT(run_test_jass(defend_callbacks));
    if (jass_rterror_pending(level.vm)) return;
    edict_t *guard = hom_guards()->units[0], *foe = hom_creep(CAPT_BASE + 1500, 0);
    edict_t *farm = hom_building(MAKEFOURCC('h','h','o','u'), HOM_ALLY, CAPT_BASE + 1500, -160);
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "watch"));
    jass_pushlighthandle(level.vm, guard, "unit");
    jass_pushlighthandle(level.vm, farm, "unit");
    jass_pushboolean(level.vm, remove_farm);
    jass_call(level.vm, 3);
    FOR_LOOP(i, remove_farm ? 1 : 2) {
        S_ResolveAttackHit(foe, farm, 10);
        G_RunEventsNow();
    }
    if (remove_farm) T_ASSERT(G_IsDeferredFree(farm));
    else T_ASSERT(farm->health.value < farm->health.max_value);
    T_EQ(G_GetCurrentOrderId(guard), G_OrderId("AImove"));
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    if (!jass_rterror_pending(level.vm)) {
        jass_pushfunction(level.vm, jass_functionbyname(level.vm, "check"));
        jass_pushinteger(level.vm, remove_farm ? 0 : 2);
        jass_call(level.vm, 1);
        T_ASSERT(jass_popboolean(level.vm));
    }
    hom_done();
}

TEST(wc3_ally_defend_callbacks, gathered_defender_redirects_before_damage_only_once) { defend_callback_hit(false); }
TEST(wc3_ally_defend_callbacks, removal_during_redirect_cancels_the_hit) { defend_callback_hit(true); }
#endif
