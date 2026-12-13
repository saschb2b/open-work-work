/*
 * t_free_spot_cliff_level.c — the free-spot search of CreateUnit and SetUnitPosition (G_FindUnitUnstuckPosition) keeps
 * to the cliff level of the point it starts from, counted at the nearest terrain corner, as 1.29.2 does (#968).
 *
 * Measured in 1.29.2 on Wintermaul DV 4 by its own script (tools/parity/probes/free-spot-cliff-level.j, results in
 * docs/games/warcraft-3/unit-placement-cells.md): its east spawns sit on cliff level 2 beside a ramp down to level 1,
 * whose corners are 128 apart. Twelve Shades of collision 0 made on a point 48 east of a level 2 corner (pile A) took
 * no cell whose centre lies nearer the level 1 corner, though such a cell is only 16 lower than the one 32 west of
 * the point, which they took; twelve made on a point 80 east of it (pile B), on level 1, took no level 2 cell. Open
 * Work Work put the wave's last five on the ramp, in the ring's east column.
 */
#ifdef BZ_TESTS

#include "test.h"
#include "../g_local.h"
#include "games/warcraft-3/common/terrain.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

#define FC_EDGE 5 // terrain corner column; it and those east of it are level 1, the ones west level 2 (x 640 on)
#define FC_Y 400.0f // world y; a pathing-cell centre on the open test map

/* The test world, its terrain corners from column FC_EDGE on one cliff level lower. */
static void fc_world(void) {
    war3mapVertex_t *vertices;
    reset_entities();
    setup_test_world();
    vertices = (war3mapVertex_t *)world.map->vertices;
    FOR_LOOP(i, world.map->width * world.map->height)
        vertices[i].level = i % world.map->width >= FC_EDGE ? 1 : 2;
}

/* Twelve units of collision 0 made on (x, FC_Y), each where the free-spot search puts it, against 1.29.2's offsets. */
static void fc_pile(float x, float const (*want)[2]) {
    fc_world();
    FOR_LOOP(i, 12) {
        edict_t *unit = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 0.0f, 0.0f);
        vec2_t const at = { x, FC_Y };
        vec2_t out;
        unit->svflags |= SVF_MONSTER;
        unit->s.model = 1;
        unit->collision = 0.0f;
        T_ASSERT(G_FindUnitUnstuckPosition(unit, &at, &out));
        unit->s.origin2 = out;
        unit->s.origin.x = out.x, unit->s.origin.y = out.y;
        gi.LinkEntity(unit);
        T_FEQ(out.x - x, want[i][0], 0.001f);
        T_FEQ(out.y - FC_Y, want[i][1], 0.001f);
    }
}

/* Pile A: 48 east of the level 2 corner at x 512, so the cells 80 east of it belong to the level 1 corner. */
TEST(wc3_free_spot_cliff_level, a_unit_on_the_upper_level_skips_the_cells_of_the_lower) {
    static float const want[12][2] = {
        { 0, 0 }, { 0, -32 }, { 0, 32 }, { -32, 32 }, { -32, 0 }, { -32, -32 }, { -32, -64 }, { 0, -64 }, { 0, 64 },
        { -32, 64 }, { -64, 64 }, { -64, 32 },
    };
    fc_pile(560.0f, want);
}

/* Pile B: 80 east of it, on level 1, so the cells 48 east of the corner are the upper level's. */
TEST(wc3_free_spot_cliff_level, a_unit_on_the_lower_level_skips_the_cells_of_the_upper) {
    static float const want[12][2] = {
        { 0, 0 }, { 0, -32 }, { 32, -32 }, { 32, 0 }, { 32, 32 }, { 0, 32 }, { 0, -64 }, { 32, -64 }, { 64, -64 },
        { 64, -32 }, { 64, 0 }, { 64, 32 },
    };
    fc_pile(592.0f, want);
}
#endif
