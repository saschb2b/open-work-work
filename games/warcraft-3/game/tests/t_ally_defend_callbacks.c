#ifdef BZ_TESTS
#include "t_utils.h"

/* #1783. Isolate an already gathered defender from the timing of the initial gathering. */
static char const defend_callbacks[] =
    "globals\n"
    "  integer points = 0\n"
    "  integer damage = 0\n"
    "  unit removeOnOrder = null\n"
    "endglobals\n"
    "function redirect takes nothing returns nothing\n"
    "  call BJassAssert(GetIssuedOrderId() == 851988, \"AImove\")\n"
    "  call BJassAssert(GetUnitCurrentOrder(GetTriggerUnit()) == 851988, \"current during redirect\")\n"
    "  call BJassAssert(GetOrderPointX() == 1600.0 and GetOrderPointY() == 300.0, \"hitter position\")\n"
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
    setup_test_world();
    level.time = 1000;
    T_ASSERT(run_test_jass(defend_callbacks));
    if (jass_rterror_pending(level.vm)) return;
    bot_t *bot = &level.bots[2];
    T_ASSERT(G_BotStart(&game.clients[2].ps, "test_idle.ai", BOT_MELEE));
    bot->flags |= BOT_DEFEND_PLAYER;
    G_SetPlayerAlliance(&game.clients[2].ps, &game.clients[1].ps, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(&game.clients[1].ps, &game.clients[2].ps, ALLIANCE_PASSIVE, true);
    edict_t *guard = make_combat_unit(MAKEFOURCC('h','f','o','o'), 420, 300, 288);
    edict_t *farm = make_combat_unit(MAKEFOURCC('h','h','o','u'), 500, 1500, 300);
    edict_t *foe = make_combat_unit(MAKEFOURCC('h','f','o','o'), 420, 1600, 300);
    guard->s.player = 2;
    farm->s.player = 1;
    farm->s.flags |= EF_BUILDING;
    foe->s.player = PLAYER_NEUTRAL_AGGRESSIVE;
    foe->unit_state->attack1.type = ATK_NORMAL;
    bot->homing = gi.MemAlloc(sizeof(*bot->homing));
    ARRAY_COUNT(bot->homing) = 1;
    *bot->homing = MAKE(botHoming_t, .unit = guard, .spawn_time = guard->spawn_time, .state = BOT_HOMING_GATHERED);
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
    else T_ASSERT(farm->health.value < 500);
    T_EQ(G_GetCurrentOrderId(guard), G_OrderId("AImove"));
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    if (!jass_rterror_pending(level.vm)) {
        jass_pushfunction(level.vm, jass_functionbyname(level.vm, "check"));
        jass_pushinteger(level.vm, remove_farm ? 0 : 2);
        jass_call(level.vm, 1);
        T_ASSERT(jass_popboolean(level.vm));
    }
    G_BotStop(2);
}

TEST(wc3_ally_defend_callbacks, gathered_defender_redirects_before_damage_only_once) { defend_callback_hit(false); }
TEST(wc3_ally_defend_callbacks, removal_during_redirect_cancels_the_hit) { defend_callback_hit(true); }
#endif
