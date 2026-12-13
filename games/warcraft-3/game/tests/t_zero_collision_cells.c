/*
 * t_zero_collision_cells.c — CreateUnit and SetUnitPosition (G_FindUnitUnstuckPosition) keep a unit off other walking
 * units by their squares of pathing cells: a unit with collision 0 still holds its own cell, and one with Ghost, Ghost
 * (Visible) or Locust holds none (#703). Every expected position is 1.29.2's, from tools/parity/probes/zero-collision-cells.j
 * (docs/games/warcraft-3/unit-placement-cells.md).
 */
#ifdef BZ_TESTS

#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void CM_SetupTestPathmap(uint32_t width, uint32_t height, uint8_t const *cells);
void CM_SetupTestWorldBounds(box2_t const *bounds);

#define ZC_CELLS 80 // pathing cells per side; the cell grid starts at ZC_ORIGIN, so (0,0) is a cell corner as in the probe
#define ZC_ORIGIN -1280.0f // world units; the map minimum the cell grid is counted from

static uint8_t zc_pathmap[ZC_CELLS * ZC_CELLS];

/* An open 80x80-cell map and no units. */
static void zc_world(void) {
    reset_entities();
    setup_test_world();
    memset(zc_pathmap, 0, sizeof(zc_pathmap));
    CM_SetupTestPathmap(ZC_CELLS, ZC_CELLS, zc_pathmap);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { ZC_ORIGIN, ZC_ORIGIN }, .max = { -ZC_ORIGIN, -ZC_ORIGIN }));
}

/* What CreateUnit does with one unit: the free-spot search from the requested point, then the unit linked there. */
static edict_t *zc_create(uint32_t class_id, float collision, float x, float y) {
    edict_t *unit = alloc_test_unit(class_id, 0.0f, 0.0f);
    vec2_t const at = { x, y };
    vec2_t out;
    unit->svflags |= SVF_MONSTER;
    unit->s.model = 1;
    unit->collision = collision;
    T_ASSERT(G_FindUnitUnstuckPosition(unit, &at, &out));
    unit->s.origin2 = out;
    unit->s.origin.x = out.x, unit->s.origin.y = out.y;
    gi.LinkEntity(unit);
    return unit;
}

/* Ten zero-collision Peasants made on (0,0), then ten on (10,10), as batches P and Q of the probe: the first keeps the
 * point and each next one takes the next free cell of the ring walk, so the second batch starts in the second ring. */
TEST(wc3_zero_collision_cells, zero_collision_units_take_one_cell_each) {
    static float const want[20][2] = {
        { 0, 0 }, { 16, -16 }, { 48, -16 }, { 48, 16 }, { 48, 48 }, { 16, 48 }, { -16, 48 }, { -16, 16 },
        { -16, -16 }, { -16, -48 }, { 16, -48 }, { 48, -48 }, { 80, -48 }, { 80, -16 }, { 80, 16 }, { 80, 48 },
        { 80, 80 }, { 48, 80 }, { 16, 80 }, { -16, 80 },
    };
    zc_world();
    FOR_LOOP(i, 20) {
        edict_t const *unit = zc_create(MAKEFOURCC('h','p','e','a'), 0.0f, i < 10 ? 0.0f : 10.0f, i < 10 ? 0.0f : 10.0f);
        T_FEQ(unit->s.origin2.x, want[i][0], 0.001f);
        T_FEQ(unit->s.origin2.y, want[i][1], 0.001f);
    }
}

/* SetUnitPathing(u, false) does not give the cell up (batch U). */
TEST(wc3_zero_collision_cells, pathing_off_still_holds_the_cell) {
    edict_t *unit;
    zc_world();
    unit = zc_create(MAKEFOURCC('h','p','e','a'), 0.0f, 0.0f, 0.0f);
    G_SetUnitFlag(unit, UNIT_FLAG_NO_PATHING, true);
    unit = zc_create(MAKEFOURCC('h','p','e','a'), 0.0f, 0.0f, 0.0f);
    T_FEQ(unit->s.origin2.x, 16.0f, 0.001f);
    T_FEQ(unit->s.origin2.y, -16.0f, 0.001f);
}

/* Units of collision 16 to 31 stand on two cells by two, their own and the ones west, south and south-west. Ten stock
 * Footmen (16) and ten Ghouls (31) made on one point (batches W and O) take every other cell, where circles put the
 * second beside the first; three Ghouls made on a zero-collision Peasant (batch H) go round its cell. */
TEST(wc3_zero_collision_cells, units_keep_their_squares_of_cells_apart) {
    static float const ring[10][2] = {
        { 0, 0 }, { -16, -48 }, { 48, -48 }, { 80, 16 }, { 80, 80 }, { 16, 80 }, { -48, 80 }, { -48, 16 }, { 112, -80 },
        { -80, -48 },
    };
    static float const ghouls[3][2] = { { 16, -16 }, { -16, 48 }, { 80, -48 } };
    zc_world();
    FOR_LOOP(k, 2) FOR_LOOP(i, 10) {
        float const x = -640.0f + 320.0f * (float)k, collision = k ? 31.0f : 16.0f;
        edict_t const *unit = zc_create(k ? MAKEFOURCC('u','g','h','o') : MAKEFOURCC('h','f','o','o'), collision, x, 0.0f);
        T_FEQ(unit->s.origin2.x, x + ring[i][0], 0.001f);
        T_FEQ(unit->s.origin2.y, ring[i][1], 0.001f);
    }
    zc_create(MAKEFOURCC('h','p','e','a'), 0.0f, 512.0f, 512.0f);
    FOR_LOOP(i, 3) {
        edict_t const *unit = zc_create(MAKEFOURCC('u','g','h','o'), 31.0f, 512.0f, 512.0f);
        T_FEQ(unit->s.origin2.x, 512.0f + ghouls[i][0], 0.001f);
        T_FEQ(unit->s.origin2.y, 512.0f + ghouls[i][1], 0.001f);
    }
}

/* Next to a cell a zero-collision Peasant holds (batch Z): a Footman (16) asked for a point 4 below it keeps the point,
 * as its square lies south and west; a Ghoul (31) asked for one 15.25 east of it, or 12 east and 12 north of its
 * north-east corner, is moved, as its square reaches back over the cell. */
TEST(wc3_zero_collision_cells, a_square_reaching_a_held_cell_is_moved) {
    edict_t const *unit;
    zc_world();
    zc_create(MAKEFOURCC('h','p','e','a'), 0.0f, -512.0f, -512.0f);
    unit = zc_create(MAKEFOURCC('h','f','o','o'), 16.0f, -496.0f, -516.0f);
    T_FEQ(unit->s.origin2.x, -496.0f, 0.001f);
    T_FEQ(unit->s.origin2.y, -516.0f, 0.001f);
    zc_create(MAKEFOURCC('h','p','e','a'), 0.0f, 0.0f, -512.0f);
    unit = zc_create(MAKEFOURCC('u','g','h','o'), 31.0f, 47.25f, -496.0f);
    T_FEQ(unit->s.origin2.x, 48.0f, 0.001f);
    T_FEQ(unit->s.origin2.y, -528.0f, 0.001f);
    zc_create(MAKEFOURCC('h','p','e','a'), 0.0f, 512.0f, -512.0f);
    unit = zc_create(MAKEFOURCC('u','g','h','o'), 31.0f, 556.0f, -468.0f);
    T_FEQ(unit->s.origin2.x, 592.0f, 0.001f);
    T_FEQ(unit->s.origin2.y, -496.0f, 0.001f);
}

/* Units with Ghost or Ghost (Visible), whatever their collision, and units with Locust hold no place: ten made on one
 * point all stay on it (batches G, V, F, E and L). */
TEST(wc3_zero_collision_cells, ghost_and_locust_units_hold_no_place) {
    static UnitAbilities_t const locust = { .abilList = "Aloc" };
    static uint32_t const ghosts[] = { UNIT_BALANCE_GHOST_INVISIBLE, UNIT_BALANCE_GHOST_VISIBLE };
    zc_world();
    FOR_LOOP(g, 2) FOR_LOOP(c, 2) {
        float const x = -640.0f + 256.0f * (float)(g * 2 + c), collision = c ? 16.0f : 0.0f;
        FOR_LOOP(i, 3) {
            edict_t *unit = zc_create(MAKEFOURCC('h','f','o','o'), collision, x, 0.0f);
            T_FEQ(unit->s.origin2.x, x, 0.001f);
            T_FEQ(unit->s.origin2.y, 0.0f, 0.001f);
            unit->runtime.flags |= ghosts[g];
        }
    }
    FOR_LOOP(i, 3) {
        edict_t *unit = zc_create(MAKEFOURCC('h','p','e','a'), 0.0f, 0.0f, 640.0f);
        T_FEQ(unit->s.origin2.x, 0.0f, 0.001f);
        T_FEQ(unit->s.origin2.y, 640.0f, 0.001f);
        unit->data.UnitAbilities = &locust;
    }
}

#endif
