#ifdef BZ_TESTS
/*
 * t_route_face_waypoint.c — #1149: a walker routed round a block heads straight for the corner it passes, not for
 * the near corner first.
 *
 * 1.29.2, tools/parity/probes/lt-tree-route.j on (4)LostTemple: a Peasant from (1600, -6400) ordered past the LTlt at
 * (2112, -6976) (4 by 4 cells) to (2280, -7250), (2300, -7200) or (2250, -7350) walked straight to the tree's south-
 * west corner, about (2020, -7037), and round it. Open Work Work's first waypoint was the north-west corner (2024,
 * -6887); from there it walked down the west face, 17 to 29 farther. Here the block is centred on the origin: the
 * start is (-512, 576) and the goal (168, -274), as on the map.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void CM_SetupTestWorldBounds(box2_t const *bounds);
void reset_entities(void);

#define RFW_SIDE 128 // pathing cells; 4096 world units of 32 a side round the origin
#define RFW_HALF 64.0f // world units; half the block's side, 4 cells of 32 like the LTlt

static vec2_t const rfw_from = { -512, 576 }, rfw_goal = { 168, -274 };

/* A flat map of 32-unit cells from -2048 to 2048 with a 4 x 4 cell block on the origin. */
static void rfw_map(void) {
    static uint8_t cells[RFW_SIDE * RFW_SIDE];
    memset(cells, 0, sizeof(cells));
    for (int y = RFW_SIDE / 2 - 2; y < RFW_SIDE / 2 + 2; y++)
        for (int x = RFW_SIDE / 2 - 2; x < RFW_SIDE / 2 + 2; x++)
            cells[y * RFW_SIDE + x] = CM_PATHING_UNWALKABLE;
    CM_SetupTestPathmap(RFW_SIDE, RFW_SIDE, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-2048, -2048}, .max = {2048, 2048}));
}

TEST(wc3_route_face_waypoint, the_first_waypoint_past_a_block_is_its_far_corner) {
    vec2_t points[8];
    cmRoutePath_t route;
    pathAccelParams_t const params = { .from = &rfw_from, .target = &rfw_goal, .radius = 16.0f, .blocked_flags = CM_PATHING_UNWALKABLE };
    rfw_map();
    T_ASSERT(!CM_LineIsPathableForRadiusFlags(&rfw_from, &rfw_goal, 16.0f, CM_PATHING_UNWALKABLE));
    T_ASSERT(CM_FindBoundedPath(&params, points, 8, &route));
    T_EQ(route.status, CM_ROUTE_COMPLETE);
    /* 1.29.2's first leg runs straight past the south-west corner, so it ends below the block's south face, on its
     * west half; the 16-cell lookahead ended it at the north-west corner (-80, 80). */
    T_ASSERT(route.count >= 1 && points[0].x < 0.0f && points[0].y < -RFW_HALF);
}

TEST(wc3_route_face_waypoint, a_walker_heads_for_the_far_corner_not_the_near_one) {
    edict_t *u = NULL;
    float top = -FLT_MAX;
    reset_entities();
    setup_test_world();
    rfw_map();
    gi.ClearWorld();
    level.time = 1000;
    level.started = level.scriptsStarted = true;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\ncall CreateUnit(Player(0),'hfoo',-512.0,576.0,0.0)\nendfunction\n"));
    FOR_LOOP(j, globals.num_edicts)
        if (g_edicts[j].inuse && g_edicts[j].class_id == MAKEFOURCC('h','f','o','o'))
            u = &g_edicts[j];
    T_NOT_NULL(u);
    if (!u) return;
    u->collision = 16.0f;
    u->unitinfo.MoveSpeed = 190.0f;
    u->s.origin2 = rfw_from;
    gi.LinkEntity(u);
    T_ASSERT(unit_issueorder(u, "move", &rfw_goal));
    FOR_LOOP(tick, 60) {
        level.time += FRAMETIME;
        globals.RunFrame();
        /* Where the walker first comes level with the block's west face. */
        if (u->s.origin2.x >= -RFW_HALF - 32.0f && top == -FLT_MAX) top = u->s.origin2.y;
    }
    /* 1.29.2 reached the face at its south-west corner, about 60 below the block's middle. */
    T_ASSERT(top < 0.0f);
    reset_entities();
    setup_test_world();
}
#endif
