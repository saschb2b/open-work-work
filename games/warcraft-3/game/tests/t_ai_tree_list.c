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
static pathTex_t *atl_wood, *atl_hall;
static uint32_t atl_frame;

static edict_t *atl_tree(float x, float y) {
    edict_t *tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), x, y);
    SP_monster_tree(tree);
    tree->pathtex = atl_wood;
    G_AddDestructable(tree);
    G_GetDestructable(tree)->item_table = (uint32_t)-1;
    tree->targtype = TARG_TREE; tree->health.value = tree->health.max_value = 100;
    return tree;
}

static pathTex_t *atl_texture(uint32_t side) {
    pathTex_t *tex = gi.MemAlloc(sizeof(*tex) + side * side * sizeof(color32_t));
    tex->width = tex->height = side;
    memset(tex->map, 255, side * side * sizeof(color32_t));
    return tex;
}

static void atl_setup(void) {
    static uint8_t cells[128 * 128];
    reset_entities();
    setup_test_world();
    setup_test_pathmap(128, 128, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-2048,-2048}, .max = {2048,2048}));
    atl_frame = level.framenum;
    level.framenum = 0; /* the map script's own start, before the first frame */
    atl_wood = atl_texture(4);
    atl_hall = atl_texture(16);
    level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[ATL_PLAYER].playerType = kPlayerTypeComputer;
    game.clients[ATL_PLAYER].jass.controller = 1;
    game.clients[ATL_PLAYER].ps.number = ATL_PLAYER;
    edict_t *hall = alloc_test_unit(MAKEFOURCC('h','t','o','w'), 0, 0);
    hall->pathtex = atl_hall;
    hall->s.player = ATL_PLAYER;
    hall->svflags |= SVF_MONSTER;
    hall->stand = unit_stand;
    hall->script_unit_types |= 1u << WC3_UNIT_TYPE_TOWNHALL;
}

static void atl_layout(float const spots[8][2]) {
    atl_setup();
    for (uint32_t i = 0; i < 8; i++) atl_trees[i] = atl_tree(spots[i][0], spots[i][1]);
}

static void atl_begin(void) { atl_layout(atl_spots); }

static void atl_end(void) {
    G_BotStop(ATL_PLAYER);
    game.clients[ATL_PLAYER].jass.controller = 0;
    reset_entities();
    gi.MemFree(atl_wood);
    gi.MemFree(atl_hall);
    level.framenum = atl_frame;
    setup_test_world();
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

/* CM_ReadDoodads prepends each record. Spawn in that order, keeping indices in file order. */
void test_placed_trees(float const spots[12][2], uint32_t const *want) {
    edict_t *placed[12];
    atl_setup();
    for (int i = 11; i >= 0; i--) {
        placed[i] = atl_tree(spots[i][0], spots[i][1]);
        G_GetDestructable(placed[i])->map_placed = true;
    }
    memcpy(atl_trees, placed, sizeof(atl_trees));
    atl_workers(10);
    atl_pass(placed + 8, want, 10);
    atl_end();
}

static void atl_shift(vec2_t offset) {
    FILTER_EDICTS(ent, ent->inuse && (ent->targtype == TARG_TREE || ent->pathtex == atl_hall))
        ent->s.origin2 = Vector2_add(&ent->s.origin2, &offset);
}

/* The hall and stand move together. Optionally run HarvestWood once before any workers exist. */
void test_wood_passes(testWood_t layout, vec2_t shift, uint32_t const *want) {
    edict_t *extra[4];
    pathTex_t *core = NULL;
    atl_layout(layout.spots);
    for (uint32_t i = 8; i < layout.count; i++) extra[i - 8] = atl_tree(layout.spots[i][0], layout.spots[i][1]);
    atl_shift(shift);
    if (layout.mine) {
        vec2_t const at = Vector2_add(&shift, layout.mine);
        edict_t *mine = alloc_test_unit(MAKEFOURCC('n','g','o','l'), at.x, at.y);
        mine->pathtex = core = atl_texture(8);
    }
    if (layout.early) atl_pass(NULL, NULL, 0);
    level.framenum += layout.delay / FRAMETIME;
    level.time += layout.delay;
    atl_workers(10);
    atl_pass(extra, want, 10);
    atl_end();
    if (core) gi.MemFree(core);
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

/* treectlrefill. Keep slot six as the next two trees stand up and T4 and T1 die. */
void test_tree_refill(vec2_t offset, bool delayed, uint32_t const *want) {
    static uint32_t const first[] = {1, 3, 2, 5, 4};
    edict_t *extra[2];
    atl_begin();
    atl_shift(offset);
    atl_workers(5);
    atl_pass(NULL, first, 5);
    if (delayed) level.framenum += 1000 / FRAMETIME;
    extra[0] = atl_tree(offset.x - 512, offset.y);
    extra[1] = atl_tree(offset.x + 640, offset.y);
    atl_trees[3]->health.value = atl_trees[0]->health.value = 0;
    atl_workers(8);
    atl_pass(extra, want, 8);
    atl_end();
}

/* The trees of a stand's first or second pass stand up. */
static void atl_stand(testRefill_t const *run, edict_t **extra, bool later) {
    for (uint32_t i = later ? run->stand : 0; i < (later ? run->count : run->stand); i++)
        *(i < 8 ? atl_trees + i : extra + i - 8) = atl_tree(run->spots[i][0], run->spots[i][1]);
}

/* A stand after startup, eight woodcutters, then the trees of run.dead gone and the ones from run.stand on standing. */
void test_tree_refills(testRefill_t run, uint32_t const *first, uint32_t const *second) {
    edict_t *extra[16];
    T_ASSERT(run.count <= 8 + sizeof(extra) / sizeof(*extra));
    atl_setup();
    level.framenum += 1000 / FRAMETIME;
    atl_stand(&run, extra, false);
    atl_workers(8);
    atl_pass(extra, first, 8);
    FOR_LOOP(i, run.stand) if (run.dead & (1u << i)) (i < 8 ? atl_trees[i] : extra[i - 8])->health.value = 0;
    atl_stand(&run, extra, true);
    atl_workers(8);
    atl_pass(extra, second, 8);
    atl_end();
}

/* 1.29.2 gave T6, T8, T7, N1, T2, N2, T3, T5 (#2725). */
TEST(wc3_ai_tree_list, a_tree_left_out_remakes_the_list_at_the_same_slot) {
    static uint32_t const second[] = {5, 7, 6, 8, 1, 9, 2, 4};
    test_tree_refill(MAKE(vec2_t, 0, 0), false, second);
}
#endif
