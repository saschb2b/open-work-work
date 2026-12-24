#ifdef BZ_TESTS
/*
 * t_walk_on.c -- units on a long way walk on while trees fall and buildings go up, and as few as possible stand until
 * their route is built (#3397, docs/games/warcraft-3/route-fields.md).
 *
 * Measured in 1.29.2 with tools/parity/probes/route-trees.j on (4)LostTemple: a Footman that crosses the map covers 2143 in
 * 8 s, and 2124 in the next 8, while a tree falls every half second. It never stands. Ours stood for 3 of those 8 s and
 * covered 1339, because every change of the obstacles threw all route fields away.
 */
#include "t_utils.h"

#define MWO_CELLS 512 // pathmap cells per side, (4)LostTemple's; a field takes several ticks to build
#define MWO_SIDE (MWO_CELLS * 16.0f) // world units from the middle to the edge
#define MWO_GAP 2000.0f // world y where the wall between the walkers and their goals has its gap, 200 wide
#define MWO_FAR 3000.0f // world y of a second gap, for when the first one is shut
#define MWO_TREES 64 // trees by the south edge, on nobody's way
#define MWO_BUILD 6 // ticks one field takes at most: 262144 cells, 65536 a tick, and one to begin
#define MWO_STEP 5.0f // world units per tick; a Footman walks 27, so one that moves less stands
#define MWO_WALK 40 // ticks of walking that are compared
#define MWO_CROWD 11 // walkers with a goal each, 1100 apart and so no neighbours; their routes take six seconds to build
#define MWO_WANTED 12 // ticks after which a route that nobody asked for again is out of the queue (HEATMAP_ASKED)
#define MWO_GOALS 24 // walkers with a goal each, more than the 16 routes that were kept at most
#define MWO_IDLE 102 // ticks after which a route that nobody went by makes room for the next one (HEATMAP_IDLE)

static uint8_t mwo_cells[MWO_CELLS * MWO_CELLS];
static edict_t *mwo_trees[MWO_TREES];
static uint32_t mwo_standing;

/* Something in the way, `half` to each side: a tree, or here a building as well. */
static edict_t *mwo_block(float x, float y, float half) {
    edict_t *ent = G_Spawn();
    ent->class_id = ent->s.class_id = MAKEFOURCC('B','0','0','X');
    G_BindEntityData(ent);
    ent->s.origin = (vec3_t){ x, y, 0 };
    ent->s.origin2 = MAKE(vec2_t, x, y);
    ent->targtype = TARG_DEBRIS;
    G_AddDestructable(ent);
    G_GetDestructable(ent)->pathing_active = true;
    ent->collision = half;
    return ent;
}

/* A plain with a wall from north to south that has two gaps in the north, and the trees. */
static void mwo_world(void) {
    reset_entities();
    setup_test_world();
    memset(mwo_cells, 0, sizeof(mwo_cells));
    FOR_LOOP(row, MWO_CELLS) {
        float const y = row * 32.0f + 16.0f - MWO_SIDE;
        if ((y > MWO_GAP && y < MWO_GAP + 200) || (y > MWO_FAR && y < MWO_FAR + 200)) continue;
        FOR_LOOP(i, 2) mwo_cells[row * MWO_CELLS + MWO_CELLS / 2 + i] = CM_PATHING_UNWALKABLE;
    }
    CM_SetupTestPathmap(MWO_CELLS, MWO_CELLS, mwo_cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { -MWO_SIDE, -MWO_SIDE }, .max = { MWO_SIDE, MWO_SIDE }));
    gi.ClearWorld();
    level.time = 1000;
    FOR_LOOP(i, MWO_TREES) mwo_trees[i] = mwo_block(-4000.0f + 128.0f * i, -7000, 32);
    mwo_standing = MWO_TREES;
    CM_BakeStaticObstacles();
}

static void mwo_fell(void) {
    if (!mwo_standing) return;
    edict_t *tree = mwo_trees[--mwo_standing];
    G_GetDestructable(tree)->pathing_active = false, tree->collision = 0;
    CM_BakeStaticObstacles();
}

static edict_t *mwo_man(float x, float y) {
    char src[200];
    edict_t *man = NULL;
    snprintf(src, sizeof(src), "function main takes nothing returns nothing\n"
             "    call CreateUnit(Player(0), 'hfoo', %.1f, %.1f, 0.0)\nendfunction\n", x, y);
    T_ASSERT(run_test_jass(src));
    FILTER_EDICTS(it, it->inuse && it->class_id == MAKEFOURCC('h','f','o','o')) man = it; /* the newest */
    T_NOT_NULL(man);
    man->collision = 31.0f, man->unitinfo.MoveSpeed = 270.0f;
    return man;
}

static void mwo_order(edict_t *man, float x, float y) { T_ASSERT(unit_issueorder(man, "move", &MAKE(vec2_t, x, y))); }

static void mwo_frame(void) {
    level.started = level.scriptsStarted = true;
    level.time += FRAMETIME;
    globals.RunFrame();
}

/* How far the man walks in so many ticks, a tree falling every `every` of them (0 = none), and in how many of them he stands. */
typedef struct { float way; int stood; } mwoWalk_t;
static mwoWalk_t mwo_walk(edict_t *man, int ticks, int every) {
    mwoWalk_t walk = { 0 };
    FOR_LOOP(tick, ticks) {
        vec2_t const from = man->s.origin2;
        if (every && tick % every == 0) mwo_fell();
        mwo_frame();
        float const step = Vector2_distance(&man->s.origin2, &from);
        walk.way += step, walk.stood += step < MWO_STEP;
    }
    return walk;
}

TEST(wc3_walk_on, nobody_stops_while_trees_fall_elsewhere) {
    mwo_world();
    edict_t *man = mwo_man(-3000, 0);
    mwo_order(man, 3000, 0);
    mwo_walk(man, 2 * MWO_BUILD, 0); /* until his first route is there */
    mwoWalk_t const calm = mwo_walk(man, MWO_WALK, 0), trees = mwo_walk(man, MWO_WALK, 5);
    T_EQ(calm.stood, 0);
    T_EQ(trees.stood, 0);
    T_ASSERT(trees.way > 0.98f * calm.way);
}

/* A building that is begun or done and a dead one that is cleared away change no cell. Four of ten rebuilds were of that kind. */
TEST(wc3_walk_on, a_rebuild_that_changes_nothing_keeps_the_routes) {
    mwo_world();
    edict_t *man = mwo_man(-3000, 0);
    mwo_order(man, 3000, 0);
    mwo_walk(man, 2 * MWO_BUILD, 0);
    uint32_t const field = man->movement->flow_generation, map = CM_GetPathRevision();
    T_NE(field, 0u);
    CM_BakeStaticObstacles();
    T_EQ(CM_GetPathRevision(), map);
    mwo_frame();
    T_EQ(man->movement->flow_generation, field);
    mwo_fell();
    T_NE(CM_GetPathRevision(), map);
}

/* One change asks for every route anew. Whoever is on his way keeps to the one he has, and a new order needn't wait for those. */
TEST(wc3_walk_on, a_new_order_goes_before_the_routes_that_are_built_again) {
    edict_t *others[10], *man;
    mwo_world();
    FOR_LOOP(i, 10) others[i] = mwo_man(-3000, -200.0f * i), mwo_order(others[i], 3000, -200.0f * i);
    man = mwo_man(-3000, 400);
    FOR_LOOP(i, 12 * MWO_BUILD) mwo_frame();
    FOR_LOOP(i, 10) T_ASSERT(others[i]->s.origin2.x > -2800);
    mwo_fell();
    mwo_frame(); /* all ten ask again */
    mwo_order(man, 3000, 400);
    mwo_walk(man, 2 * MWO_BUILD + 1, 0); /* the one under way, then his */
    T_ASSERT(man->s.origin2.x > -3000 + MWO_STEP);
}

/* A field takes longer to build than a map with a dozen computers goes without a change. */
TEST(wc3_walk_on, a_route_is_built_while_a_tree_falls_every_tick) {
    mwo_world();
    edict_t *man = mwo_man(-3000, 0);
    mwo_order(man, 3000, 0);
    T_ASSERT(mwo_walk(man, MWO_WALK, 1).way > 500);
}

/* His old route leads through the gap that a building shuts before him. */
TEST(wc3_walk_on, a_building_in_the_way_is_walked_round) {
    mwo_world();
    edict_t *man = mwo_man(-1500, 1500);
    mwo_order(man, 2000, MWO_GAP);
    for (int i = 0; i < 200 && man->s.origin2.x < -400; i++) mwo_frame();
    T_ASSERT(man->s.origin2.x >= -400 && man->s.origin2.x < -100);
    mwo_block(32, MWO_GAP + 100, 128);
    CM_BakeStaticObstacles();
    FOR_LOOP(i, 400) {
        mwo_frame();
        T_ASSERT(fabsf(man->s.origin2.x - 32) > 100 || fabsf(man->s.origin2.y - MWO_GAP - 100) > 100);
    }
    T_ASSERT(Vector2_distance(&man->s.origin2, &MAKE(vec2_t, 2000, MWO_GAP)) < 40);
}

/* The field from before says that nothing leads from here to there, which holds no longer: he waits for the next one. */
TEST(wc3_walk_on, a_way_that_opened_is_taken) {
    vec2_t const to = { 1500, MWO_GAP + 100 };
    uint32_t field = 0;
    mwo_world();
    edict_t *man = mwo_man(-600, 1000), *trees[] = { mwo_block(32, MWO_GAP + 100, 128), mwo_block(32, MWO_FAR + 100, 128) };
    CM_BakeStaticObstacles();
    FOR_LOOP(i, 2 * MWO_BUILD) field = CM_RequestHeatmapForPointFlags(NULL, &to, man->collision, CM_PATHING_UNWALKABLE), mwo_frame();
    T_ASSERT(CM_FlowIsCurrent(field) && CM_FlowCanReach(field, 600, 1000) && !CM_FlowCanReach(field, -600, 1000));
    G_GetDestructable(trees[0])->pathing_active = false, trees[0]->collision = 0;
    CM_BakeStaticObstacles();
    T_ASSERT(field && !CM_FlowIsCurrent(field));
    mwo_order(man, to.x, to.y);
    for (int i = 0; i < 140 && man->movement; i++) { /* he has none any more once he is there */
        T_ASSERT(!man->movement->flow_unreachable);
        mwo_frame();
    }
    T_ASSERT(Vector2_distance(&man->s.origin2, &to) < 40);
}

/* Men who need a route each, for their places are far from one another. */
static void mwo_crowd(edict_t **men) {
    FOR_LOOP(i, MWO_CROWD) {
        men[i] = mwo_man(-3000, -200.0f * i);
        mwo_order(men[i], 6000, 6500 - 1100.0f * i);
    }
}

/* Before his route is built a walker searches for a way himself, and one that isn't too long he finds. A tree that falls
 * elsewhere leaves it as open as it was. */
TEST(wc3_walk_on, the_way_a_walker_found_himself_outlives_a_tree) {
    edict_t *others[MWO_CROWD], *man;
    mwo_world();
    man = mwo_man(-3000, 400);
    mwo_crowd(others);
    mwo_order(man, 3000, 6500);
    mwo_walk(man, 2, 0);
    T_EQ(mwo_walk(man, 2 * MWO_BUILD, 5).stood, 0);
}

/* Every order to a far place asks for a route. After the next order nobody wants it any more, and in a game of twelve
 * computers two hundred of those were built one after the other while everybody else stood. */
TEST(wc3_walk_on, routes_that_nobody_wants_any_more_are_not_built) {
    edict_t *others[MWO_CROWD], *man;
    cmPathJobStatus_t queue;
    mwo_world();
    man = mwo_man(-3000, -6000); /* so far from the gap that he doesn't find it himself */
    mwo_crowd(others);
    mwo_frame();
    FOR_LOOP(i, MWO_CROWD) T_ASSERT(unit_issueimmediateorder(others[i], "stop"));
    mwo_walk(man, MWO_WANTED, 0);
    mwo_order(man, 3000, -6000);
    mwo_walk(man, 2 * MWO_BUILD, 0); /* the one under way, then his */
    T_ASSERT(Vector2_distance(&man->s.origin2, &MAKE(vec2_t, -3000, -6000)) > MWO_STEP);
    CM_GetPathJobStatus(&queue);
    T_EQ(queue.pending_jobs, 0);
}

/* A second click a little beside the first: the route to the first leads there as well until the second one's is built. */
TEST(wc3_walk_on, a_new_goal_beside_the_old_one_stops_nobody) {
    mwo_world();
    edict_t *man = mwo_man(-3000, 0);
    mwo_order(man, 3000, 0);
    mwo_walk(man, 2 * MWO_BUILD, 0);
    mwo_order(man, 3000, 600);
    T_EQ(mwo_walk(man, 2 * MWO_BUILD, 0).stood, 0);
    mwo_order(man, 6000, -6000); /* far from both: this one needs a route of its own first */
    T_ASSERT(mwo_walk(man, MWO_BUILD, 0).stood > 0);
}

/* A computer's captain calls his group to where he is about once a second, and he walks. With a dozen groups in the queue
 * the route to such a place was seldom built before the next call, and then it led on for less than a second. */
TEST(wc3_walk_on, a_dozen_groups_called_anew_every_second_are_on_their_way) {
    edict_t *men[MWO_CROWD];
    mwo_world();
    FOR_LOOP(k, MWO_CROWD) men[k] = mwo_man(-3000 - 100.0f * k, -6000); /* they don't find the gap themselves */
    FOR_LOOP(i, 20) {
        FOR_LOOP(k, MWO_CROWD) mwo_order(men[k], 6000 - 30.0f * i, 6500 - 1100.0f * k);
        FOR_LOOP(tick, 10) mwo_frame();
    }
    FOR_LOOP(k, MWO_CROWD) T_ASSERT(Vector2_distance(&men[k]->s.origin2, &MAKE(vec2_t, -3000 - 100.0f * k, -6000)) > 2500);
}

/* One who found a way himself needs a route as well, but not as soon as one who stands. */
TEST(wc3_walk_on, one_who_stands_goes_before_those_who_found_a_way) {
    edict_t *others[8], *man;
    mwo_world();
    FOR_LOOP(i, 8) others[i] = mwo_man(-3000 - 100.0f * i, 400), mwo_order(others[i], i < 4 ? 3000 : 6000, 6500 - 1100.0f * (i % 4));
    man = mwo_man(-3000, -6000);
    mwo_order(man, 3000, -6000);
    mwo_walk(man, 2 * MWO_BUILD, 0); /* the one under way, then his */
    FOR_LOOP(i, 8) T_ASSERT(Vector2_distance(&others[i]->s.origin2, &MAKE(vec2_t, -3000 - 100.0f * i, 400)) > 200);
    T_ASSERT(Vector2_distance(&man->s.origin2, &MAKE(vec2_t, -3000, -6000)) > MWO_STEP);
}

/* Sixteen routes were kept at most. With more goals than that each new one took the place of one that somebody was on the way
 * by. Those that nobody goes by any more do make room for the next ones. */
TEST(wc3_walk_on, two_dozen_routes_are_kept_while_they_are_in_use) {
    edict_t *men[MWO_GOALS];
    mwo_world();
    FOR_LOOP(k, MWO_GOALS) men[k] = mwo_man(-3000 - 100.0f * k, -6000);
    FOR_LOOP(k, MWO_GOALS) mwo_order(men[k], k < MWO_GOALS / 2 ? 3000 : 6000, 6500 - 1100.0f * (k % (MWO_GOALS / 2)));
    FOR_LOOP(i, MWO_GOALS * MWO_BUILD) mwo_frame();
    FOR_LOOP(i, 2 * MWO_BUILD) {
        mwo_frame();
        FOR_LOOP(k, MWO_GOALS) T_ASSERT(men[k]->movement->flow_generation);
    }
    T_EQ(CM_GetTestPathPerfStats().fields_held, (uint32_t)MWO_GOALS);
    FOR_LOOP(k, MWO_GOALS) T_ASSERT(unit_issueimmediateorder(men[k], "stop"));
    FOR_LOOP(i, MWO_IDLE) mwo_frame();
    FOR_LOOP(k, 8) mwo_order(men[k], 4500, 6500 - 1100.0f * k);
    FOR_LOOP(i, 8 * MWO_BUILD) mwo_frame();
    FOR_LOOP(k, 8) T_ASSERT(men[k]->movement->flow_generation);
    T_EQ(CM_GetTestPathPerfStats().fields_held, (uint32_t)MWO_GOALS);
}
#endif
