#ifdef BZ_TESTS
#include "t_step_rows.h"
#include "../ai/bot_hit.h"

/* #1372. The movement itself was visible, but neither trigger received the step's point. */
static edict_t *flee_point_world(edict_t **foe) {
    setup_test_world();
    level.time = 1050;
    level.bots[2].flags = BOT_UNITS_FLEE;
    game.clients[2].jass.controller = 1;
    G_SetPlayerAlliance(&game.clients[2].ps, &game.clients[1].ps, ALLIANCE_PASSIVE, false);
    edict_t *unit = make_combat_unit(MAKEFOURCC('h','f','o','o'), 420, 500, 0);
    *foe = make_combat_unit(MAKEFOURCC('h','p','e','a'), 200, 440, 0);
    unit->s.player = 2;
    (*foe)->s.player = 1;
    unit->health.value = 409;
    step_rows(unit, false);
    step_rows(*foe, false);
    return unit;
}

static void flee_point_hit(bool rooted) {
    edict_t *foe, *unit = flee_point_world(&foe);
    if (rooted) unit->aiflags |= AI_IMMOBILE;
    uint32_t const from = level.events.write;
    T_DamageEx(unit, foe, 5, true);
    uint32_t player = 0, direct = 0;
    for (uint32_t i = from; i < level.events.write; i++) {
        gameEvent_t const *event = G_QueuedEvent(i);
        if (event->edict != unit || event->value != G_OrderId("move")) continue;
        player += event->type == EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER;
        direct += event->type == EVENT_UNIT_ISSUED_POINT_ORDER;
    }
    T_EQ(player, rooted ? 0u : 1u);
    T_EQ(direct, rooted ? 0u : 1u);
    if (rooted) {
        T_ASSERT(G_GetCurrentOrderId(unit) != G_OrderId("move"));
        return;
    }
    T_ASSERT(unit->currentmove && unit->currentmove->proc == CAbilityMove);
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("move"));
    vec2_t point;
    T_ASSERT(G_GetIssuedOrderPoint(unit, &point));
    T_FEQ(point.x, 690, 0.01f);
    T_FEQ(point.y, 0, 0.01f);
}

TEST(wc3_flee_point_order, reports_the_step_away_from_the_hitter) { flee_point_hit(false); }
TEST(wc3_flee_point_order, rejected_walk_has_no_event) { flee_point_hit(true); }

static void flee_point_finish(bool replace) {
    edict_t *foe, *unit = flee_point_world(&foe);
    bot_t *bot = &level.bots[2];
    bot->homing = gi.MemAlloc(sizeof(*bot->homing));
    ARRAY_COUNT(bot->homing) = 1;
    *bot->homing = MAKE(botHoming_t, .unit = unit, .spawn_time = unit->spawn_time, .state = BOT_HOMING_FIGHT,
                       .foe = foe, .foe_born = foe->spawn_time);
    T_ASSERT(G_BotFleeHit(unit, foe));
    G_BotGatherHome(bot);
    T_EQ(bot->homing->foe, foe);
    T_EQ(G_GetCurrentOrderId(unit), G_OrderId("move"));
    if (replace) T_ASSERT(unit_issueorder(unit, "move", &MAKE(vec2_t, 900, 0)));
    unit->s.origin2 = unit->goalentity->s.origin2;
    uint32_t const from = level.events.write;
    unit->currentmove->think(unit);
    T_EQ(G_GetCurrentOrderId(unit), 0u);
    uint32_t ends = 0;
    for (uint32_t i = from; i < level.events.write; i++) {
        gameEvent_t const *event = G_QueuedEvent(i);
        if (event->edict == unit && event->type == EVENT_UNIT_ISSUED_ORDER && event->value == 851974) ends++;
    }
    T_EQ(ends, replace ? 0u : 1u);
    G_BotGatherHome(bot);
    T_EQ(bot->homing->foe, replace ? NULL : foe);
    G_BotStop(2);
}

TEST(wc3_flee_point_order, finished_step_issues_immediate_order) { flee_point_finish(false); }
TEST(wc3_flee_point_order, replacement_walk_does_not_finish_the_step) { flee_point_finish(true); }
#endif
