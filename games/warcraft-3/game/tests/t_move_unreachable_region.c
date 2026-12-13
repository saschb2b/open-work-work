#ifdef BZ_TESTS
/*
 * t_move_unreachable_region.c — a unit ordered to a point it could stand on, in a pocket closed to it, walks round to
 * its own ground's cell nearest the point and stops there (issue #685, docs/games/warcraft-3/move-unreachable-goal.md).
 *
 * Measured in 1.29.2 (tools/parity/probes/move-into-pit.j): a Peasant ordered into the walled pit on (4)LostTemple
 * walks the long way round to the pit's far side and stops at the cell nearest the point, from the north-east after
 * 4100 units. Open Work Work's first walked on for good (the order kept the walkable point and the move chased it back
 * and forth), then, once orders knew regions, stopped at the near wall: the search for a stand point was capped at
 * twice the straight distance, as it is for a point inside a solid shape.
 *
 * Covered (IssuePointOrder through the JASS native, then the real G_RunFrame scheduler) on a flat map with a pocket of
 * the pit's shape: a thick wall toward the unit, a thin one on the far side, and a barrier on from the thick wall that
 * makes the far side a long walk round. The unit walks round and stops with its order done against the far wall.
 * Every order asks the walkable region of its unit's size, so the labels for each size are kept: orders that
 * alternate between a Peasant and a Rifleman flood the map once per size, not once per order.
 */

#include <math.h>
#include <string.h>
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
struct routePerfStats_s;
void CM_ResetTestPathPerfStats(void);
extern struct routePerfStats_s CM_GetTestPathPerfStats(void);

#define UR_CELLS 128 // pathmap cells per side; 4096 world units, -2048 .. 2048
#define UR_CELL 32.0f // world units; one pathing cell
#define UR_RUN_TICKS 300 // ticks of 100 ms; 30 s, time for the 3400-unit walk round at the Peasant's 190
#define UR_SPEED 190.0f // world units/s; the Peasant's speed

static uint8_t ur_cells[UR_CELLS * UR_CELLS];

/* Set every cell whose centre lies in x0 .. x1, y0 .. y1 (world units) closed or open. */
static void ur_rect(float x0, float y0, float x1, float y1, bool closed) {
    FOR_LOOP(cy, UR_CELLS) FOR_LOOP(cx, UR_CELLS) {
        float const x = -UR_CELLS * 16.0f + cx * UR_CELL + 16.0f, y = -UR_CELLS * 16.0f + cy * UR_CELL + 16.0f;
        if (x > x0 && x < x1 && y > y0 && y < y1)
            ur_cells[cy * UR_CELLS + cx] = closed ? CM_PATHING_UNWALKABLE : 0;
    }
}

/* The pocket: walls round x -320 .. 384, y -384 .. 384, two cells thick but eight toward the east (x 128 .. 384), so
 * its walkable inside is x -256 .. 128; and a barrier on from the east wall, north to the map's edge and 1200 south. */
static void ur_pocket(void) {
    memset(ur_cells, 0, sizeof(ur_cells));
    ur_rect(-320, -384, 384, 384, true);
    ur_rect(-256, -320, 128, 320, false);
    ur_rect(128, 384, 384, 2048, true);
    ur_rect(128, -1600, 384, -384, true);
}

TEST(wc3_move_unreachable_region, a_peasant_ordered_into_a_closed_pocket_walks_round_to_its_far_wall) {
    edict_t *unit = NULL;
    vec2_t const goal = { -64.0f, 0.0f };
    float walked = 0.0f;
    int tick;

    ur_pocket();
    reset_entities();
    setup_test_world();
    CM_SetupTestPathmap(UR_CELLS, UR_CELLS, ur_cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-UR_CELLS * 16.0f, -UR_CELLS * 16.0f},
                                          .max = {UR_CELLS * 16.0f, UR_CELLS * 16.0f}));
    gi.ClearWorld();
    level.time = 1000;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "  call CreateUnit(Player(0), 'hpea', 900.0, 0.0, 0.0)\n"
                           "endfunction\n"));
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].class_id == MAKEFOURCC('h','p','e','a'))
            unit = g_edicts + i;
    T_NOT_NULL(unit);
    if (!unit)
        return;
    unit->collision = 16.0f, unit->unitinfo.MoveSpeed = UR_SPEED;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "  local group g = CreateGroup()\n"
                           "  call GroupEnumUnitsOfPlayer(g, Player(0), null)\n"
                           "  call BJassAssert(IssuePointOrder(FirstOfGroup(g), \"move\", -64.0, 0.0), \"order taken\")\n"
                           "endfunction\n"));
    for (tick = 0; tick < UR_RUN_TICKS && unit->movement; tick++) {
        vec2_t const from = unit->s.origin2;
        level.started = level.scriptsStarted = true;
        level.time += FRAMETIME;
        globals.RunFrame();
        walked += Vector2_distance(&from, &unit->s.origin2);
    }
    fprintf(stderr, "wc3_move_unreachable_region: stopped %d after %d ticks, %.0f walked, at (%.0f, %.0f), %.0f from the "
            "point\n", !unit->movement, tick, walked, unit->s.origin2.x, unit->s.origin2.y,
            Vector2_distance(&unit->s.origin2, &goal));
    T_NULL(unit->movement); /* the order ended at the wall */
    T_ASSERT(unit->s.origin2.x < -320.0f); /* the far side's west wall, the ground nearest the point */
    T_ASSERT(fabsf(unit->s.origin2.y) < 64.0f);
    T_ASSERT(walked > 3000.0f); /* round the barrier, not through the pocket */
}

TEST(wc3_move_unreachable_region, orders_of_two_unit_sizes_label_the_map_once_each) {
    edict_t *small, *large;
    vec2_t const goal = { -64.0f, 0.0f };
    vec2_t out;

    ur_pocket();
    reset_entities();
    setup_test_world();
    CM_SetupTestPathmap(UR_CELLS, UR_CELLS, ur_cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-UR_CELLS * 16.0f, -UR_CELLS * 16.0f},
                                          .max = {UR_CELLS * 16.0f, UR_CELLS * 16.0f}));
    small = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 900.0f, 0.0f);
    large = alloc_test_unit(MAKEFOURCC('h','r','i','f'), 900.0f, 200.0f);
    small->collision = 16.0f, large->collision = 32.0f; /* two and three pathing cells */
    CM_ResetTestPathPerfStats();
    FOR_LOOP(i, 8) {
        T_ASSERT(M_MoveStandPoint(i & 1 ? large : small, &goal, &out));
        T_ASSERT(out.x < -320.0f); /* the far wall, outside the pocket, for both sizes */
    }
    T_EQ(CM_GetTestPathPerfStats().region_labels, 2); /* one flood per size; it was one per order */
}
#endif
