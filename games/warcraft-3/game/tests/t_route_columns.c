#ifdef BZ_TESTS
/*
 * t_route_columns.c — a long route walks straight along its column first and turns for the corner late (#1430,
 * docs/games/warcraft-3/pathfinding.md "Straight first").
 *
 * 1.29.2, Wintermaul DV 4: a Shade from (-3600, 4641) to Left_Move_1 (-3584, -3792), whose straight line is shut by a
 * wall with a gap at x -4096..-3712 near y -1000, kept x -3600 down to y 645 (4000 of the 5640 to the gap), then cut
 * across to it. Open Work Work's flow field blended every descending neighbour, so the walker headed about 24° off
 * the axis at once and was at x -4096 by y 3560: a crowd narrowed into one file. Here: a band across the map at
 * y 1500 with a gap at x -900..-500, a Footman at (0, 0) ordered to (0, 3000).
 */

#include <string.h>
#include "t_utils.h"

#define RC_CELLS 192 // pathmap cells per side; 6144 world units
#define RC_BAND_Y 1504.0f // world y of the band's lower edge
#define RC_GAP_MIN -896.0f // world x of the gap's west edge
#define RC_GAP_MAX -512.0f // world x of the gap's east edge

static uint8_t rc_cells[RC_CELLS * RC_CELLS];

/* The band, two cells deep, across the whole map but for the gap. */
static void rc_world(void) {
    int const cy = (int)((RC_BAND_Y + RC_CELLS * 16.0f) / 32.0f);
    reset_entities();
    setup_test_world();
    memset(rc_cells, 0, sizeof(rc_cells));
    FOR_LOOP(cx, RC_CELLS) {
        float const x = cx * 32.0f - RC_CELLS * 16.0f;
        if (x >= RC_GAP_MIN && x < RC_GAP_MAX) continue;
        FOR_LOOP(row, 2) rc_cells[(cy + row) * RC_CELLS + cx] = CM_PATHING_UNWALKABLE;
    }
    CM_SetupTestPathmap(RC_CELLS, RC_CELLS, rc_cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-RC_CELLS * 16.0f, -RC_CELLS * 16.0f},
                                          .max = {RC_CELLS * 16.0f, RC_CELLS * 16.0f}));
    gi.ClearWorld();
    level.time = 1000;
}

/* 1.29.2's walker held its column for about 70% of the way to the gap. Here the gap is 1500 north and 500 to 900 west;
 * by y 600 the walker has not left its column, and it still passes the gap and arrives. */
TEST(wc3_route_columns, a_walker_keeps_its_column_before_turning_for_the_gap) {
    edict_t *unit = NULL;
    float drift = 0;
    rc_world();
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "  call CreateUnit(Player(0), 'hfoo', 0., 0., 90.)\n"
                           "endfunction\n"));
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o')) unit = ent;
    T_NOT_NULL(unit);
    if (!unit) return;
    T_ASSERT(unit_issueorder(unit, "move", &MAKE(vec2_t, 0.0f, 3000.0f)));
    level.started = level.scriptsStarted = true;
    for (int i = 0; i < 400 && unit->movement; i++) {
        level.time += FRAMETIME;
        globals.RunFrame();
        if (unit->s.origin2.y < 600.0f) drift = MAX(drift, fabsf(unit->s.origin2.x));
    }
    fprintf(stderr, "wc3_route_columns: drift before y 600 %.1f, end (%.0f, %.0f)\n", drift, unit->s.origin2.x,
            unit->s.origin2.y);
    T_ASSERT(drift < 32.0f);
    T_FEQ(unit->s.origin2.x, 0.0f, 32.0f);
    T_FEQ(unit->s.origin2.y, 3000.0f, 32.0f);
    reset_entities();
    setup_test_world();
}
#endif
