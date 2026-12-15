#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

/* Each Move already asks for the walker's region. An isolated goal or a blocked wall should need no
 * second flood, even when several units receive the same order from opposite sides. */
TEST(wc3_stand_region_cost, repeated_orders_reuse_the_walkable_region) {
    uint8_t cells[64 * 64] = { 0 };
    vec2_t const island = { 16, 16 }, wall = { -112, 16 }, open = { -420, 10 };
    vec2_t out;
    setup_test_world();
    for (int y = 28; y < 36; y++)
        for (int x = 28; x < 36; x++)
            if (x < 31 || x > 32 || y < 31 || y > 32)
                cells[x + y * 64] = CM_PATHING_UNWALKABLE;
    CM_SetupTestPathmap(64, 64, cells);
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','p','e','a'), -640, 16);
    unit->collision = 16;
    CM_ResetTestPathPerfStats();
    T_ASSERT(M_MoveStandPoint(unit, &open, &out));
    T_ASSERT(out.x == open.x && out.y == open.y);
    T_ASSERT(M_MoveStandPoint(unit, &wall, &out));
    T_ASSERT(out.x == -144 && out.y == 16);
    FOR_LOOP(i, 8) {
        unit->s.origin.x = i & 1 ? 640 : -640;
        T_ASSERT(M_MoveStandPoint(unit, &island, &out));
        T_ASSERT(out.x == (i & 1 ? 176 : -144) && out.y == 16);
    }
    fprintf(stderr, "wc3_stand_region_cost: %u heatmap iterations, %u region builds\n",
            CM_GetTestPathPerfStats().heatmap_iterations, CM_GetTestPathPerfStats().region_labels);
    T_EQ(CM_GetTestPathPerfStats().region_labels, 1);
    T_EQ(CM_GetTestPathPerfStats().heatmap_iterations, 0);

    /* A walk budget still needs prices. The component alone would accept the distant open point. */
    T_ASSERT(!CM_ClosestReachablePointWithinForRadiusFlags(&unit->s.origin2, &open, 16, CM_PATHING_UNWALKABLE, 64, &out));
    T_ASSERT(CM_GetTestPathPerfStats().heatmap_iterations > 0);

    /* Open the pocket. A direct query before Move rebuilds its labels must ignore the stale region. */
    for (int y = 31; y <= 32; y++)
        for (int x = 33; x < 36; x++)
            CM_SetTerrainPathingFlags(&MAKE(vec2_t, (x - 32) * 32 + 16, (y - 32) * 32 + 16), CM_PATHING_UNWALKABLE, false);
    CM_BakeStaticObstacles();
    T_ASSERT(CM_ClosestReachablePointForRadius(&unit->s.origin2, &island, 16, &out));
    T_ASSERT(out.x == island.x && out.y == island.y);
}
#endif
