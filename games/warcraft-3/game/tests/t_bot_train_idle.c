#ifdef BZ_TESTS
/*
 * #1606: 1.29.2's computer trains one unit at a time in each producer. On the Plunder Isle kit (stock human.ai,
 * 50000 gold, every EVENT_PLAYER_UNIT_TRAIN_START and _FINISH logged, buildlogq) its Town Hall started each Peasant
 * 1 s after the last one finished and its Barracks each Footman 2 s after, never two at once. The engine filled
 * queues up to MAX_BUILD_QUEUE: seven Peasants and seven Footmen in the first frame, so common.ai's StartUnit counted
 * them all at once and OneBuildLoop ran through human.ai's build_sequence in a quarter of 1.29.2's time.
 */
#include "../g_local.h"
#include "../ai/bot_trainer.h"
#include "t_utils.h"
#include "shared/test.h"

#define BTI_PLAYER 2 // the computer player's slot, as in t_bot.c

/* A finished building of BTI_PLAYER that trains Footmen (the profile's Trains column). */
static edict_t *bti_barracks(float x, UnitProfile_t const *profile) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','b','a','r'), x, 0);
    ent->s.player = BTI_PLAYER; ent->svflags |= SVF_MONSTER;
    ent->data.UnitProfile = profile;
    ent->health.value = ent->health.max_value = 1000;
    return ent;
}

static player_t *bti_player(void) {
    player_t *player = &game.clients[BTI_PLAYER].ps;
    player->stats[PLAYERSTATE_RESOURCE_GOLD] = 10000;
    player->stats[PLAYERSTATE_RESOURCE_LUMBER] = 10000;
    player->stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 200;
    player->stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 0;
    return player;
}

TEST(wc3_bot_train_idle, a_request_trains_one_unit_in_an_idle_producer_only) {
    static UnitProfile_t const profile = { .trains = "hfoo" };
    player_t *player;
    edict_t *barracks;
    reset_entities(); setup_test_world(); InitUnitData();
    player = bti_player();
    barracks = bti_barracks(64, &profile);

    T_ASSERT(G_BotProduce(player, 3, MAKEFOURCC('h','f','o','o'), -1));
    T_EQ(G_ProductionQueueCount(barracks), 1);
    T_ASSERT(!G_BotProduce(player, 1, MAKEFOURCC('h','f','o','o'), -1)); /* busy: StartUnit's false ends the pass */
    T_EQ(G_ProductionQueueCount(barracks), 1);
}

TEST(wc3_bot_train_idle, each_idle_producer_takes_one_unit_of_a_request) {
    static UnitProfile_t const profile = { .trains = "hfoo" };
    player_t *player;
    edict_t *first, *second;
    reset_entities(); setup_test_world(); InitUnitData();
    player = bti_player();
    first = bti_barracks(64, &profile);
    second = bti_barracks(-64, &profile);

    T_ASSERT(G_BotProduce(player, 3, MAKEFOURCC('h','f','o','o'), -1));
    T_EQ(G_ProductionQueueCount(first), 1);
    T_EQ(G_ProductionQueueCount(second), 1);
}

/* The native's answer paces the build order: false while every producer of the unit trains (Scripts/
 * test_set_produce_busy.ai asserts each answer; a failed one is a pending MissingAIAction error). */
TEST(wc3_bot_train_idle, set_produce_refuses_a_unit_whose_every_producer_trains) {
    static UnitProfile_t const profile = { .trains = "hfoo" };
    player_t *player;
    edict_t *barracks;
    reset_entities(); setup_test_world(); InitUnitData();
    player = bti_player();
    barracks = bti_barracks(64, &profile);

    T_ASSERT(G_BotStart(player, "test_set_produce_busy.ai", BOT_MELEE));
    G_BotRunFrame();
    T_ASSERT(level.bots[BTI_PLAYER].vm && !jass_rterror_pending(level.bots[BTI_PLAYER].vm));
    T_EQ(G_ProductionQueueCount(barracks), 1);
    T_ASSERT(!G_BotRequestWaits(player, MAKEFOURCC('h','f','o','o'), -1));
    G_BotStop(BTI_PLAYER);
    /* With no producer at all the request waits for nothing either (#2905). */
    G_FreeEdict(barracks);
    T_ASSERT(!G_BotRequestWaits(player, MAKEFOURCC('h','f','o','o'), -1));
}

/* buildlogq at 150 s: the Barracks trained the fourth Footman and the fifth lacked food; the Blacksmith behind it
 * waited until that Footman started. A busy producer stays busy when the price is missing too; an idle one short of
 * it keeps the request waiting (#2905). */
TEST(wc3_bot_train_idle, a_busy_producer_short_of_food_is_still_busy) {
    static UnitProfile_t const profile = { .trains = "hfoo" };
    player_t *player;
    edict_t *barracks;
    reset_entities(); setup_test_world(); InitUnitData();
    player = bti_player();
    barracks = bti_barracks(64, &profile);
    player->stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 0;
    T_ASSERT(G_BotRequestWaits(player, MAKEFOURCC('h','f','o','o'), -1));
    player->stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 200;
    T_ASSERT(G_BotProduce(player, 1, MAKEFOURCC('h','f','o','o'), -1));
    player->stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 0;
    T_EQ(G_ProductionQueueCount(barracks), 1);
    T_EQ(G_GetTrainCommandState(&game.clients[BTI_PLAYER], barracks, MAKEFOURCC('h','f','o','o'), NULL, 0),
         BUILD_COMMAND_UNAFFORDABLE);
    T_ASSERT(!G_BotRequestWaits(player, MAKEFOURCC('h','f','o','o'), -1));
}

/* buildlogq, native: the Construction Site Indicator of an ordered Blacksmith (G_CreateBuildPreview, a spawned unit
 * of the building's type shown to its owner only) counted as a finished Blacksmith, so human.ai's c_smith_done
 * asked for its researches and they were queued in the indicator 2 s before the worker began building; one of a
 * Barracks took Footmen. The indicator is no unit of the player's. */
TEST(wc3_bot_train_idle, a_construction_site_indicator_trains_nothing_and_counts_as_nothing) {
    static UnitProfile_t const profile = { .trains = "hfoo" };
    edict_t *builder, *preview;
    player_t *player;
    reset_entities(); setup_test_world(); InitUnitData();
    player = bti_player();
    builder = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    builder->s.player = BTI_PLAYER; builder->svflags |= SVF_MONSTER;
    preview = G_CreateBuildPreview(builder, MAKEFOURCC('h','b','a','r'), &MAKE(vec2_t, 256, 0));
    T_ASSERT(preview);
    preview->data.UnitProfile = &profile;
    preview->health.value = preview->health.max_value = 1000;

    T_ASSERT(!G_BotUnitAlive(preview));
    T_EQ(G_BotProduce(player, 1, MAKEFOURCC('h','f','o','o'), -1), 0);
    T_EQ(G_ProductionQueueCount(preview), 0);
    T_ASSERT(G_BotStart(player, "test_bot_preview_count.ai", BOT_MELEE));
    G_BotRunFrame();
    T_ASSERT(level.bots[BTI_PLAYER].vm && !jass_rterror_pending(level.bots[BTI_PLAYER].vm));
    G_BotStop(BTI_PLAYER);
}
#endif
