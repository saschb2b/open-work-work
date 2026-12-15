#ifdef BZ_TESTS
/*
 * t_tree_approach_detour.c: a worker walking to its tree goes round standing units as a move does (#1871).
 *
 * tools/parity/probes/wisp-tree-route.j: Player 3's Night Elf start on Lost Temple, the first starting Wisp ordered
 * to harvest the nearest tree (7296, 1344) from (7112, 2272), past the other four starting Wisps standing at
 * (7176, 2217), (7048, 2217), (7149, 2144) and (7075, 2144). 1.29.2's Wisp went east along y 2286 to x 7240 and
 * then south, as a Wisp ordered to `move` to the tree's point did; it reached the tree 5.0 s after the order. Open
 * Work Work's walked straight through the 74-wide gap between the two Wisps at y 2144 and was there in 3.75 s.
 * Here the scene is shifted so the tree stands at the origin.
 */

#include <math.h>
#include <string.h>
#include "t_utils.h"
#include "test.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

void harvest_start(edict_t *self, edict_t *target);
void SP_monster_tree(edict_t *self);

#define TAD_RADIUS 16.0f // world units; Wisp collision size in 1.29.2's UnitBalance.slk, every Wisp here
#define TAD_SPEED 270.0f // world units/s; Wisp move speed in UnitBalance.slk
#define TAD_TURN 0.6f // radians per 0.03 s movement update; Wisp turnRate in UnitData.slk
#define TAD_PROPWIN 60.0f // degrees; Wisp propWin in UnitData.slk: it walks only within this of its heading
#define TAD_CELLS 96 // pathmap cells per side, 32 world units each; 3072 wide holds the scene round the origin
#define TAD_ROW 836.0f // world units; y halfway between the two rows of standing Wisps (873 and 800)
#define TAD_EAST -88.0f // world units; the east Wisps' x (-120) plus two collision radii: east of this is round them

/* A Wisp-sized unit the scheduler drives with the production callbacks. */
static edict_t *tad_unit(float x, float y) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','p','e','a'), x, y);
    ent->svflags |= SVF_MONSTER;
    ent->movetype = MOVETYPE_STEP;
    ent->collision = TAD_RADIUS;
    ent->unitinfo.MoveSpeed = TAD_SPEED;
    ent->unitinfo.TurnSpeed = TAD_TURN, ent->unitinfo.PropWindow = DEG2RAD(TAD_PROPWIN);
    ent->s.model = 1; /* IS_HOLLOW requires a model */
    ent->stand = unit_stand;
    ent->think = monster_think;
    ent->die = unit_die;
    ent->health.value = ent->health.max_value = 120.0f;
    gi.LinkEntity(ent);
    unit_stand(ent);
    return ent;
}

/* A tree with a 2x2-cell footprint, as t_lumber_crowd.c makes one. */
static edict_t *tad_tree(void) {
    edict_t *tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), 0.0f, 0.0f);
    pathTex_t *tex = gi.MemAlloc(sizeof(*tex) + 4 * sizeof(color32_t));
    SP_monster_tree(tree);
    if (!G_GetDestructable(tree)) G_AddDestructable(tree);
    G_GetDestructable(tree)->item_table = (uint32_t)-1;
    tree->targtype = TARG_TREE;
    tree->health.value = tree->health.max_value = 5000.0f;
    memset(tex, 0, sizeof(*tex) + 4 * sizeof(color32_t));
    tex->width = tex->height = 2;
    FOR_LOOP(i, 4) tex->map[i].b = 0xff;
    tree->pathtex = tex;
    tree->collision = 0.0f;
    gi.LinkEntity(tree);
    return tree;
}

/* The probe's scene, the tree at the origin, with or without the idle Wisps; returns the walker, not yet ordered. */
static edict_t *tad_scene(edict_t **tree, bool idle) {
    static uint8_t cells[TAD_CELLS * TAD_CELLS];
    vec2_t const spots[] = { { -120.0f, 873.0f }, { -248.0f, 873.0f }, { -147.0f, 800.0f }, { -221.0f, 800.0f } };
    reset_entities();
    setup_test_world();
    memset(cells, 0, sizeof(cells));
    CM_SetupTestPathmap(TAD_CELLS, TAD_CELLS, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-TAD_CELLS * 16.0f, -TAD_CELLS * 16.0f}, .max = {TAD_CELLS * 16.0f, TAD_CELLS * 16.0f}));
    level.time = 1000;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    *tree = tad_tree();
    FOR_LOOP(i, idle ? 4 : 0) tad_unit(spots[i].x, spots[i].y);
    edict_t *walker = tad_unit(-184.0f, 928.0f);
    walker->facing = DEG2RAD(270.0f);
    CM_BakeStaticObstacles();
    return walker;
}

/* The walker's x where it first crosses between the two rows of standing Wisps, or NAN within `limit` ticks. */
static float tad_crossing(edict_t *walker, int limit) {
    FOR_LOOP(t, limit) {
        level.started = level.scriptsStarted = true;
        level.time += FRAMETIME;
        globals.RunFrame();
        if (walker->s.origin2.y < TAD_ROW)
            return walker->s.origin2.x;
    }
    return NAN;
}

/* 1.29.2: the harvesting Wisp went round the standing Wisps on the east, at x 7240 (-56 here). */
TEST(wc3_tree_approach_detour, harvest_walk_goes_round_standing_units) {
    edict_t *tree, *walker = tad_scene(&tree, true);
    harvest_start(walker, tree);
    float const x = tad_crossing(walker, 60);
    T_ASSERT(!isnan(x));
    T_ASSERT(x > TAD_EAST);
}

/* With nobody in the way the walk stays straight: it crosses the rows' line where the straight line does (-166). */
TEST(wc3_tree_approach_detour, harvest_walk_stays_straight_on_an_open_field) {
    edict_t *tree, *walker = tad_scene(&tree, false);
    harvest_start(walker, tree);
    float const x = tad_crossing(walker, 60);
    T_ASSERT(!isnan(x));
    T_FEQ(x, -166.0f, 8.0f);
}

#include "t_tree_approach_gap.inc"
#endif
