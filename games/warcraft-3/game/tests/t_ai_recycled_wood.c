/* #1170. 1.29.2's harvest passes count only the workers the AI itself sent to work. A recycled woodcutter takes the
 * two mine orders, then the next HarvestWood pass sends it back to a tree with 851974 and smart; a recycled
 * gold worker gets a third 851974 and harvest from the next HarvestGold pass (Plunder Isle, custom script
 * ClearHarvestAI + Harvest*(0,20) every second). The AI's own workers at work keep their jobs. */
#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void unit_stand(edict_t *self);
void SP_monster_tree(edict_t *self);

#define RW_PLAYER 2 // Computer slot

static edict_t *rw_tree, *rw_mine;

static edict_t *rw_begin(bool tree) {
    static UnitAbilities_t const deposit = { .abilList = "Agld" };
    static UnitAbilities_t const gather = { .abilList = "Ahar" };
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[RW_PLAYER].playerType = kPlayerTypeComputer;
    game.clients[RW_PLAYER].jass.controller = 1;
    game.clients[RW_PLAYER].ps.number = RW_PLAYER;
    edict_t *hall = alloc_test_unit(MAKEFOURCC('h','t','o','w'), 0, 0);
    hall->s.player = RW_PLAYER;
    hall->svflags |= SVF_MONSTER;
    hall->stand = unit_stand;
    hall->script_unit_types |= 1u << WC3_UNIT_TYPE_TOWNHALL;
    rw_mine = alloc_test_unit(MAKEFOURCC('n','g','o','l'), 512, 576);
    rw_mine->s.player = PLAYER_NEUTRAL_PASSIVE;
    rw_mine->svflags |= SVF_MONSTER;
    rw_mine->data.UnitAbilities = &deposit;
    rw_mine->resources = 10000;
    rw_tree = tree ? alloc_test_unit(MAKEFOURCC('L','T','l','t'), -704, 448) : NULL;
    if (tree) {
        SP_monster_tree(rw_tree);
        G_AddDestructable(rw_tree);
        G_GetDestructable(rw_tree)->item_table = (uint32_t)-1;
        rw_tree->targtype = TARG_TREE;
        rw_tree->health.value = rw_tree->health.max_value = 100;
    }
    edict_t *worker = unit_create(RW_PLAYER, MAKEFOURCC('h','p','e','a'), &MAKE(vec2_t, -768, 0), 270);
    worker->data.UnitAbilities = &gather;
    worker->script_unit_types |= 1u << WC3_UNIT_TYPE_PEON;
    return worker;
}

static void rw_end(void) {
    G_BotStop(RW_PLAYER);
    game.clients[RW_PLAYER].jass.controller = 0;
    reset_entities();
}

/* One ClearHarvestAI pass; returns the worker's order ids it published, in order, as a count of matches with ids. */
static uint32_t rw_pass(edict_t *worker, bool gold, uint32_t const *ids, uint32_t count) {
    uint32_t from = level.events.write, next = 0;
    G_BotClearHarvest(&game.clients[RW_PLAYER].ps);
    G_BotHarvest(&game.clients[RW_PLAYER].ps, 0, 20, gold);
    for (uint32_t i = from; i < level.events.write; ++i) {
        gameEvent_t const *event = G_QueuedEvent(i);
        if (event->edict != worker || (event->type != EVENT_PLAYER_UNIT_ISSUED_ORDER &&
            event->type != EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER)) continue;
        T_ASSERT(next < count);
        if (next < count) T_EQ((uint32_t)event->value, ids[next]);
        ++next;
    }
    return next;
}

static uint32_t const rw_wood[] = {851974, 851971}, rw_gold[] = {851974, 852018};

TEST(wc3_ai_recycled_wood, recycled_woodcutter_returns_to_a_tree_at_the_next_pass) {
    edict_t *worker = rw_begin(true);
    T_EQ(rw_pass(worker, false, rw_wood, 2), 2u);
    T_EQ(G_GetIssuedOrderTarget(worker), rw_tree);
    T_EQ(rw_pass(worker, false, NULL, 0), 0u); /* the AI's own woodcutter keeps its job */
    G_BotRecycleGuardPosition(worker);
    T_EQ(G_GetIssuedOrderTarget(worker), rw_mine);
    T_EQ(rw_pass(worker, false, rw_wood, 2), 2u);
    T_EQ(G_GetIssuedOrderTarget(worker), rw_tree);
    T_EQ(rw_pass(worker, false, NULL, 0), 0u);
    rw_end();
}

TEST(wc3_ai_recycled_wood, recycled_gold_worker_takes_a_third_harvest_at_the_next_pass) {
    edict_t *worker = rw_begin(true);
    T_EQ(rw_pass(worker, true, rw_gold, 2), 2u);
    T_EQ(rw_pass(worker, true, NULL, 0), 0u);
    G_BotRecycleGuardPosition(worker);
    T_EQ(rw_pass(worker, true, rw_gold, 2), 2u);
    T_EQ(G_GetIssuedOrderTarget(worker), rw_mine);
    T_EQ(rw_pass(worker, true, NULL, 0), 0u);
    rw_end();
}

/* A worker the map ordered to the mine is not one of the AI's: the first pass gives it its own assignment. */
TEST(wc3_ai_recycled_wood, a_map_ordered_gold_worker_is_taken_for_wood) {
    edict_t *worker = rw_begin(true);
    T_ASSERT(unit_issuetargetorder(worker, "harvest", rw_mine));
    T_EQ(rw_pass(worker, false, rw_wood, 2), 2u);
    T_EQ(G_GetIssuedOrderTarget(worker), rw_tree);
    rw_end();
}

/* Membership is runtime only: stopping the AI, a reused slot and a load all forget it. The saved world has no
 * tree, as the fixture has no destructable data for one. */
TEST(wc3_ai_recycled_wood, stop_reuse_and_load_forget_the_assignment) {
    cstring_t path = Test_TempPath("recycled-wood.bin");
    edict_t *worker = rw_begin(false);
    T_EQ(rw_pass(worker, true, rw_gold, 2), 2u);
    G_BotStop(RW_PLAYER);
    T_EQ(rw_pass(worker, true, rw_gold, 2), 2u);
    ++worker->spawn_time;
    T_EQ(rw_pass(worker, true, rw_gold, 2), 2u);
    T_ASSERT(WriteGame(path));
    T_EQ(rw_pass(worker, true, NULL, 0), 0u);
    T_ASSERT(ReadGame(path));
    T_EQ(rw_pass(worker, true, rw_gold, 2), 2u);
    remove(path);
    rw_end();
}
#endif
