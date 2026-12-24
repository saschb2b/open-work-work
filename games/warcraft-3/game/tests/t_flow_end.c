#ifdef BZ_TESTS
/* #3394: CM_FlowEndForRadiusFlags tells where a flow field to a point ends before anybody builds it. It has to be the
 * field's own end, or a mover that follows the field gives it up too early or runs to and fro at its last cell. */
#include "test.h"
#include "t_utils.h"

#define FLE_CELLS 64 // path cells a side of the world, 2048 units
#define FLE_HALF (FLE_CELLS * 16.0f) // distance; from the world's middle to its edge

/* The finished field to `goal`. */
static uint32_t fle_field(vec2_t const *goal, float size) {
    uint32_t field = 0;
    FOR_LOOP(i, 16) {
        if ((field = CM_RequestHeatmapForPointFlags(NULL, goal, size, CM_PATHING_UNWALKABLE))) break;
        CM_ProcessPathJobs(65536);
    }
    return field;
}

/* A goal on open ground, one in the middle of a wood and one at its edge, for a small and a large mover, with units
 * standing where the way ends. */
TEST(wc3_pathfinding, the_end_told_for_a_way_is_its_fields_own) {
    static uint8_t cells[FLE_CELLS * FLE_CELLS];
    vec2_t const goals[] = { { -300, 40 }, { 330, 10 }, { 210, -150 } };
    float const sizes[] = { 16, 48 };
    reset_entities();
    setup_test_world();
    memset(cells, 0, sizeof(cells));
    FOR_LOOP(y, 16) FOR_LOOP(x, 16) cells[(24 + y) * FLE_CELLS + 38 + x] = CM_PATHING_UNWALKABLE;
    CM_SetupTestPathmap(FLE_CELLS, FLE_CELLS, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { -FLE_HALF, -FLE_HALF }, .max = { FLE_HALF, FLE_HALF }));
    FOR_LOOP(i, 3) FOR_LOOP(j, 2) {
        vec2_t end;
        T_ASSERT(CM_FlowEndForRadiusFlags(&goals[i], sizes[j], CM_PATHING_UNWALKABLE, &end));
        edict_t *unit = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), end.x, end.y);
        unit->svflags |= SVF_MONSTER, unit->collision = 32;
        CM_ResetTestPathPerfStats();
        T_ASSERT(CM_FlowEndForRadiusFlags(&goals[i], sizes[j], CM_PATHING_UNWALKABLE, &end));
        T_EQ(CM_GetTestPathPerfStats().unit_stamps, 0u);
        uint32_t const field = fle_field(&goals[i], sizes[j]);
        T_ASSERT(field && CM_FlowReachedGoal(field, end.x, end.y));
        if (!i) T_ASSERT(end.x == goals[i].x && end.y == goals[i].y);
        else T_ASSERT(Vector2_distance(&end, &goals[i]) > 32);
    }
}
#endif
