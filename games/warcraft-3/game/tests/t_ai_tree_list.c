/* #1226. 1.29.2's computer town lists up to eight trees at its first wood pass and sends its woodcutters to the
 * slots in turn, across passes (retail probes treectl, treectl2, treectlkill and treectlrefill: Plunder Isle, every
 * tree within 1500 of the hall removed and eight placed by script, custom script ClearHarvestAI + HarvestWood(0, 20)
 * every second, the five starting Peasants and then new ones). The trees are T1..T8 in creation order. */
#ifdef BZ_TESTS
#include "t_utils.h"

#define ATL_PLAYER 2 // Computer slot

/* The probes' trees, including T5 and T6 at the same distance. The southern T6 comes first. */
static float const atl_spots[][2] = {{-896, 0}, {0, -640}, {-576, -576}, {704, -192}, {-768, 320}, {320, -768},
                                     {-1024, -320}, {896, -512}};
static edict_t *atl_trees[8];

static edict_t *atl_tree(float x, float y) {
    edict_t *tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), x, y);
    SP_monster_tree(tree);
    G_AddDestructable(tree);
    G_GetDestructable(tree)->item_table = (uint32_t)-1;
    tree->targtype = TARG_TREE; tree->health.value = tree->health.max_value = 100;
    return tree;
}

static void atl_layout(float const spots[8][2]) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[ATL_PLAYER].playerType = kPlayerTypeComputer;
    game.clients[ATL_PLAYER].jass.controller = 1;
    game.clients[ATL_PLAYER].ps.number = ATL_PLAYER;
    edict_t *hall = alloc_test_unit(MAKEFOURCC('h','t','o','w'), 0, 0);
    hall->s.player = ATL_PLAYER;
    hall->svflags |= SVF_MONSTER;
    hall->stand = unit_stand;
    hall->script_unit_types |= 1u << WC3_UNIT_TYPE_TOWNHALL;
    for (uint32_t i = 0; i < 8; i++) atl_trees[i] = atl_tree(spots[i][0], spots[i][1]);
}

static void atl_begin(void) { atl_layout(atl_spots); }

static void atl_end(void) {
    G_BotStop(ATL_PLAYER);
    game.clients[ATL_PLAYER].jass.controller = 0;
    reset_entities();
}

static void atl_workers(uint32_t count) {
    static UnitAbilities_t const gather = { .abilList = "Ahar" };
    for (uint32_t i = 0; i < count; i++) {
        vec2_t pos = {300 + 40 * (i % 5), -300.0f - 40 * (i / 5)};
        edict_t *worker = unit_create(ATL_PLAYER, MAKEFOURCC('h','p','e','a'), &pos, 270);
        worker->data.UnitAbilities = &gather;
        worker->script_unit_types |= 1u << WC3_UNIT_TYPE_PEON;
    }
}

/* One ClearHarvestAI + HarvestWood(0, 20) pass; checks the trees of its smart orders, in the order given, against
 * want, numbers into atl_trees (or the extra trees from 8). */
static void atl_pass(edict_t *const *extra, uint32_t const *want, uint32_t count) {
    uint32_t from = level.events.write, next = 0;
    G_BotClearHarvest(&game.clients[ATL_PLAYER].ps);
    G_BotHarvest(&game.clients[ATL_PLAYER].ps, 0, 20, false);
    for (uint32_t i = from; i < level.events.write; ++i) {
        gameEvent_t const *event = G_QueuedEvent(i);
        if (event->type != EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER || event->value != 851971) continue;
        T_ASSERT(next < count);
        if (next < count) T_EQ(G_GetIssuedOrderTarget(event->edict), want[next] < 8 ? atl_trees[want[next]] : extra[want[next] - 8]);
        ++next;
    }
    T_EQ(next, count);
}

/* A crowded first pass can choose trees beyond the first eight created. */
void test_twelve_trees(float const spots[12][2], uint32_t const *want) {
    edict_t *extra[4];
    atl_layout(spots);
    for (uint32_t i = 8; i < 12; i++) extra[i - 8] = atl_tree(spots[i][0], spots[i][1]);
    atl_workers(10);
    atl_pass(extra, want, 10);
    atl_end();
}

/* The flat-map range probes send ten Peasants in one pass, recording every target in order. */
void test_tree_orders(float const spots[8][2], uint32_t const *want, uint32_t count) {
    atl_layout(spots);
    atl_workers(10);
    atl_pass(NULL, want, count);
    atl_end();
}

/* treectl: 1-5 at the start; the eight of the next pass 6, 7, 8, 1, ..., 5 while the first five still cut 1-5; six
 * more then 6, 7, 8, 1, 2, 3. */
TEST(wc3_ai_tree_list, woodcutters_take_the_listed_trees_in_turn_across_passes) {
    static uint32_t const first[] = {1, 3, 2, 5, 4}, second[] = {0, 7, 6, 1, 3, 2, 5, 4}, third[] = {0, 7, 6, 1, 3, 2};
    atl_begin();
    atl_workers(5);
    atl_pass(NULL, first, 5);
    atl_workers(8);
    atl_pass(NULL, second, 8);
    atl_workers(6);
    atl_pass(NULL, third, 6);
    atl_end();
}

/* treectl2: four trees nearer than all eight stood up before the third scene's workers; none got one. */
TEST(wc3_ai_tree_list, trees_standing_up_later_are_not_listed) {
    static uint32_t const first[] = {1, 3, 2, 5, 4}, second[] = {0, 7, 6, 1, 3, 2, 5, 4};
    atl_begin();
    atl_workers(5);
    atl_pass(NULL, first, 5);
    atl_tree(-512, 0);
    atl_workers(8);
    atl_pass(NULL, second, 8);
    atl_end();
}

/* treectlkill: T4 (slot 2) and T1 (slot 6, the next) died with no other tree standing; the eight of the next pass
 * got T8, T7, T2, T3, T6, T5, T8, T7. */
TEST(wc3_ai_tree_list, a_dead_trees_slot_is_passed_over) {
    static uint32_t const first[] = {1, 3, 2, 5, 4}, second[] = {7, 6, 1, 2, 5, 4, 7, 6};
    atl_begin();
    atl_workers(5);
    atl_pass(NULL, first, 5);
    atl_trees[3]->health.value = atl_trees[0]->health.value = 0;
    atl_workers(8);
    atl_pass(NULL, second, 8);
    atl_end();
}

/* treectlrefill: two nearer trees N1 (-512,0) and N2 (640,0) stood up as T4 and T1 died; the eight of the next pass
 * got T5, T8, T7, N1, T2, N2, T6, T3: a list made afresh, the turn at slot 6 still. TODO: retail's last two, T6
 * before T3 though T3 is nearer, are its list's heap order (G_BotListTrees); ours are nearest first. */
TEST(wc3_ai_tree_list, a_tree_left_out_remakes_the_list_at_the_same_slot) {
    static uint32_t const first[] = {1, 3, 2, 5, 4}, second[] = {4, 7, 6, 8, 1, 9, 2, 5};
    edict_t *extra[2];
    atl_begin();
    atl_workers(5);
    atl_pass(NULL, first, 5);
    extra[0] = atl_tree(-512, 0);
    extra[1] = atl_tree(640, 0);
    atl_trees[3]->health.value = atl_trees[0]->health.value = 0;
    atl_workers(8);
    atl_pass(extra, second, 8);
    atl_end();
}
#endif
