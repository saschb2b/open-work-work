#ifdef BZ_TESTS
#include "t_utils.h"
#include "../ai/bot_captain.h"
#include "../skills/s_skills.h"

enum { CAPTAIN_KILL_FOE = 0, CAPTAIN_KILL_BOT = 1 };

typedef struct {
    player_t *player;
    botCaptain_t *captain;
    edict_t *first, *second, *dead, *target;
} captainKillTest_t;

static char const captain_kill_script[] =
    "globals\n"
    "  unit first = null\n"
    "  unit second = null\n"
    "  integer playerFirst = 0\n"
    "  integer playerSecond = 0\n"
    "  integer unitFirst = 0\n"
    "  integer unitSecond = 0\n"
    "  boolean redirect = false\n"
    "endglobals\n"
    "function CheckPoint takes unit u returns nothing\n"
    "  call BJassAssert(u == first or u == second, \"only eligible members report AImove\")\n"
    "  call BJassAssert(GetPlayerState(Player(1), PLAYER_STATE_RESOURCE_LUMBER) == 4, \"before native returns\")\n"
    "  call BJassAssert(GetOrderPointX() == 100.0 and GetOrderPointY() == -340.0, \"target position\")\n"
    "  call BJassAssert(GetOrderTarget() == null, \"point order has no widget\")\n"
    "endfunction\n"
    "function OnPlayerPoint takes nothing returns nothing\n"
    "  local unit u = GetTriggerUnit()\n"
    "  if GetIssuedOrderId() == 851988 then\n"
    "    call CheckPoint(u)\n"
    "    call BJassAssert(GetUnitCurrentOrder(u) == 851988, \"current AImove\")\n"
    "    if u == first then\n"
    "      set playerFirst = playerFirst + 1\n"
    "      if redirect then\n"
    "        call BJassAssert(IssuePointOrder(first, \"move\", -320.0, 0.0), \"callback can order a move\")\n"
    "      endif\n"
    "    else\n"
    "      set playerSecond = playerSecond + 1\n"
    "    endif\n"
    "  endif\n"
    "endfunction\n"
    "function OnUnitPoint takes nothing returns nothing\n"
    "  local unit u = GetTriggerUnit()\n"
    "  if GetIssuedOrderId() == 851988 then\n"
    "    call CheckPoint(u)\n"
    "    if not redirect then\n"
    "      call BJassAssert(GetUnitCurrentOrder(u) == 851988, \"unit listener current AImove\")\n"
    "    endif\n"
    "    if u == first then\n"
    "      set unitFirst = unitFirst + 1\n"
    "    else\n"
    "      set unitSecond = unitSecond + 1\n"
    "    endif\n"
    "  endif\n"
    "endfunction\n"
    "function WatchAssault takes unit a, unit b, boolean replace returns nothing\n"
    "  local trigger playerOrder = CreateTrigger()\n"
    "  local trigger unitOrder = CreateTrigger()\n"
    "  set first = a\n"
    "  set second = b\n"
    "  set redirect = replace\n"
    "  call TriggerRegisterPlayerUnitEvent(playerOrder, Player(1), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
    "  call TriggerAddAction(playerOrder, function OnPlayerPoint)\n"
    /* The fixture's common.j omits the unit point-order constant. */
    "  call TriggerRegisterUnitEvent(unitOrder, first, ConvertUnitEvent(76))\n"
    "  call TriggerRegisterUnitEvent(unitOrder, second, ConvertUnitEvent(76))\n"
    "  call TriggerAddAction(unitOrder, function OnUnitPoint)\n"
    "endfunction\n"
    "function SawAssault takes integer count returns boolean\n"
    "  return playerFirst == count and playerSecond == count and unitFirst == count and unitSecond == count\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "endfunction\n";

static edict_t *captain_kill_unit(uint32_t owner, float x, float y) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, y);
    unit->s.player = owner;
    unit->s.flags |= EF_UNIT;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand;
    unit->unitinfo.MoveSpeed = 270.0f;
    gi.LinkEntity(unit);
    unit_stand(unit);
    return unit;
}

static captainKillTest_t captain_kill_begin(bool redirect) {
    reset_entities();
    setup_test_world();
    mapInfo_t *map = (mapInfo_t *)level.mapinfo;
    map->players[CAPTAIN_KILL_FOE].playerType = kPlayerTypeHuman;
    map->players[CAPTAIN_KILL_BOT].playerType = kPlayerTypeComputer;
    game.clients[CAPTAIN_KILL_FOE].mapplayer = &map->players[CAPTAIN_KILL_FOE];
    game.clients[CAPTAIN_KILL_BOT].mapplayer = &map->players[CAPTAIN_KILL_BOT];
    game.clients[CAPTAIN_KILL_BOT].jass.controller = 1; /* MAP_CONTROL_COMPUTER */
    captainKillTest_t scene = {
        .player = &game.clients[CAPTAIN_KILL_BOT].ps,
        .captain = level.bots[CAPTAIN_KILL_BOT].captains + BOT_CAPTAIN_ATTACK,
        .first = captain_kill_unit(CAPTAIN_KILL_BOT, 0.0f, 0.0f),
        .second = captain_kill_unit(CAPTAIN_KILL_BOT, -32.0f, 32.0f),
        .dead = captain_kill_unit(CAPTAIN_KILL_BOT, 0.0f, -32.0f),
        .target = captain_kill_unit(CAPTAIN_KILL_FOE, 100.0f, -340.0f),
    };
    bool const ready = run_test_jass(captain_kill_script);
    T_ASSERT(ready);
    if (!ready) return (captainKillTest_t){0};
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "WatchAssault"));
    jass_pushlighthandle(level.vm, scene.first, "unit");
    jass_pushlighthandle(level.vm, scene.second, "unit");
    jass_pushboolean(level.vm, redirect);
    jass_call(level.vm, 3);

    T_ASSERT(G_BotStart(scene.player, "test_attack_move_kill_event.ai", BOT_MELEE));
    G_BotInitAssault(scene.player);
    T_ASSERT(G_BotAddAssault(scene.player, 3, scene.first->class_id));
    ARRAY_COUNT(scene.captain->strays) = 0; /* the captain has found them near by now, and sends them instead of calling them */
    scene.dead->health.value = 0.0f;
    jass_t *ai = level.bots[CAPTAIN_KILL_BOT].vm;
    jass_pushfunction(ai, jass_functionbyname(ai, "SetAssaultTarget"));
    jass_pushlighthandle(ai, scene.target, "unit");
    jass_call(ai, 1);
    return scene;
}

static void captain_kill_expect(int32_t count) {
    T_ASSERT(!jass_rterror_pending(level.vm));
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "SawAssault"));
    jass_pushinteger(level.vm, count);
    jass_call(level.vm, 1);
    T_ASSERT(jass_popboolean(level.vm));
}

/* Whether the captain's AImove has this member on its way. It is a plain walk: nobody on it takes an enemy by itself
 * (player-ai-captain-fight.md). */
static bool captain_kill_walks(edict_t *unit) {
    return G_GetCurrentOrderId(unit) == G_OrderId("AImove") && unit->currentmove &&
        unit->currentmove->proc == CAbilityMove && !S_AttackMoveWalking(unit);
}

TEST(wc3_attack_move_kill_event, publishes_each_live_members_point_order_before_returning_to_ai) {
    captainKillTest_t const scene = captain_kill_begin(false);
    if (!scene.player) return;
    G_BotRunNow(scene.player);
    T_EQ(scene.player->stats[PLAYERSTATE_RESOURCE_LUMBER], 5);
    T_ASSERT(captain_kill_walks(scene.first));
    T_ASSERT(captain_kill_walks(scene.second));
    T_ASSERT(!captain_kill_walks(scene.dead));
    captain_kill_expect(1);

    scene.player->stats[PLAYERSTATE_RESOURCE_LUMBER] = 4;
    G_BotAttackMoveKill(scene.player, NULL);
    scene.target->health.value = 0.0f;
    G_BotAttackMoveKill(scene.player, scene.target);
    G_RunEvents();
    jass_runevents(level.vm);
    captain_kill_expect(1);

    /* 1.29.2's AttackMoveKill turns a retreating group round, which is on its way home by then (#2139). */
    scene.target->health.value = 500.0f;
    G_BotSetCaptainHome(scene.player, 1, -300.0f, 0.0f);
    G_BotCaptainReturn(&level.bots[CAPTAIN_KILL_BOT], BOT_CAPTAIN_RETREATING);
    G_RunEventsNow();
    T_EQ(G_GetCurrentOrderId(scene.first), G_OrderId("move"));
    T_EQ(G_GetCurrentOrderId(scene.second), G_OrderId("move"));
    captain_kill_expect(1);
    G_BotAttackMoveKill(scene.player, scene.target);
    captain_kill_expect(2);
    T_ASSERT(!captain_kill_walks(scene.dead));
}

TEST(wc3_attack_move_kill_event, the_callback_can_replace_the_first_members_order) {
    captainKillTest_t const scene = captain_kill_begin(true);
    if (!scene.player) return;
    G_BotRunNow(scene.player);
    T_EQ(scene.player->stats[PLAYERSTATE_RESOURCE_LUMBER], 5);
    T_EQ(G_GetCurrentOrderId(scene.first), G_OrderId("move"));
    T_ASSERT(captain_kill_walks(scene.second));
    captain_kill_expect(1);
}
#endif
