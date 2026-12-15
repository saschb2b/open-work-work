#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

/* stand-mirror.j leaves a two-by-two island and one open quadrant inside a blocked rectangle.
 * The east face is one cell farther because the even footprint extends toward negative x. */
static void sc_layout(int side, int sx, int sy) {
    uint8_t cells[64 * 64] = { 0 };
    for (int j = -22; j < 22; j++)
        for (int i = -23; i < 23; i++) {
            bool const corner = (2 * i + 1) * sx >= 15 && (2 * j + 1) * sy >= 15;
            bool const island = i >= -1 && i <= 0 && j >= -1 && j <= 0;
            if (i * side > -14 && !corner && !island)
                cells[(j + 32) * 64 + i + 32] = CM_PATHING_UNWALKABLE;
        }
    CM_SetupTestPathmap(64, 64, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-1024, -1024}, .max = {1024, 1024}));
}

TEST(wc3_stand_corner, disconnected_click_from_both_sides_of_each_corner) {
    vec2_t const click = { 16, 16 };
    reset_entities();
    setup_test_world();
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 16, 16);
    unit->collision = 16;
    for (int side = -1; side <= 1; side += 2)
        for (int sx = -1; sx <= 1; sx += 2)
            for (int sy = -1; sy <= 1; sy += 2) {
                vec2_t out;
                sc_layout(side, sx, sy);
                CM_ResetTestPathPerfStats();
                unit->s.origin.x = click.x - side * 672;
                T_ASSERT(M_MoveStandPoint(unit, &click, &out));
                int const face = side > 0 ? -448 : 480;
                T_EQ(out.x, click.x + (sx == side ? face : sx * 256));
                T_EQ(out.y, click.y + (sx == side ? 0 : sy * 256));
                T_EQ(CM_GetTestPathPerfStats().region_labels, 1);
                T_EQ(CM_GetTestPathPerfStats().heatmap_iterations, 0);
            }
    /* The south approach has the same choice between the facing wall and a northeast corner. */
    sc_layout(1, 1, 1);
    unit->s.origin2 = MAKE(vec2_t, 16, -800);
    vec2_t out;
    T_ASSERT(M_MoveStandPoint(unit, &click, &out));
    T_EQ(out.x, 16);
    T_EQ(out.y, -720);
}

/* stand-rim.j moves the order one cell into the island. The same corner now wins.
 * A separate obstacle in front of the facing wall also rules out a direct approach. */
TEST(wc3_stand_corner, edge_click_requires_an_open_approach) {
    vec2_t const click = { 16, 16 }, inside = { 48, 16 }, block = { -528, 16 };
    vec2_t out;
    reset_entities();
    setup_test_world();
    sc_layout(1, 1, -1);
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','p','e','a'), -656, 16);
    unit->collision = 16;
    for (int j = -1; j <= 0; j++)
        CM_SetTerrainPathingFlags(&MAKE(vec2_t, 48, 16 + j * 32), CM_PATHING_UNWALKABLE, false);
    CM_BakeStaticObstacles();
    T_ASSERT(M_MoveStandPoint(unit, &click, &out));
    T_EQ(out.x, -432);
    T_ASSERT(M_MoveStandPoint(unit, &inside, &out));
    T_EQ(out.x, 272);
    T_EQ(out.y, -240);
    CM_SetTerrainPathingFlags(&block, CM_PATHING_UNWALKABLE, true);
    CM_BakeStaticObstacles();
    T_ASSERT(M_MoveStandPoint(unit, &click, &out));
    T_EQ(out.x, 272);
    T_EQ(out.y, -240);
}

/* Like move-into-pit.j q1, the click is inside the pit and the nearest exit lies across it.
 * The nearer wall is visible, but the walker must take the long route to the far corner. */
TEST(wc3_stand_corner, interior_click_keeps_the_far_side_of_a_pit) {
    uint8_t cells[64 * 64] = { 0 };
    vec2_t const click = { 16, 16 };
    vec2_t out;
    reset_entities();
    setup_test_world();
    for (int j = -12; j < 12; j++)
        for (int i = -12; i < 11; i++) {
            bool const pit = i >= -5 && i <= 6 && j >= -3 && j <= 1;
            if (!pit && !(i <= -6 && j >= 6))
                cells[(j + 32) * 64 + i + 32] = CM_PATHING_UNWALKABLE;
        }
    CM_SetupTestPathmap(64, 64, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-1024, -1024}, .max = {1024, 1024}));
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 912, 16);
    unit->collision = 16;
    T_ASSERT(M_MoveStandPoint(unit, &click, &out));
    T_EQ(out.x, -176);
    T_EQ(out.y, 240);
}

/* An off-axis approach like unit-detection-reach.j must close immediately and finish the order. */
TEST(wc3_stand_corner, walker_closes_on_the_island_and_stops_at_the_wall) {
    vec2_t const click = { 16, 16 };
    reset_entities();
    setup_test_world();
    sc_layout(1, 1, -1);
    gi.ClearWorld();
    level.time = 1000;
    edict_t *unit = NULL;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "  call CreateUnit(Player(0), 'hpea', -656., -60., 0.)\n"
                           "endfunction\n"));
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','p','e','a')) unit = ent;
    T_NOT_NULL(unit);
    if (!unit)
        return;
    unit->collision = 16;
    unit->unitinfo.MoveSpeed = 350;
    T_ASSERT(unit_issueorder(unit, "move", &click));
    level.started = level.scriptsStarted = true;
    for (int tick = 0; tick < 50 && unit->movement; tick++) {
        float const before = Vector2_distance(&unit->s.origin2, &click);
        level.time += FRAMETIME;
        globals.RunFrame();
        T_ASSERT(Vector2_distance(&unit->s.origin2, &click) <= before);
    }
    T_NULL(unit->movement);
    T_FEQ(unit->s.origin.x, -432, 16);
    T_FEQ(unit->s.origin.y, 16, 16);
    reset_entities();
}
#endif
