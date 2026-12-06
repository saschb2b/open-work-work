/*
 * t_createunit_ring.c — the free-spot search of CreateUnit and SetUnitPosition (G_FindUnitUnstuckPosition) against
 * 1.29.2's 0x8bf620: the point itself, then up to 31 rings of 32-unit pathing cells, each walked counter-clockwise from
 * the cell east of its south-west corner, each hit placed on its cell's center.
 */
#ifdef BZ_TESTS

#include "test.h"
#include "../g_local.h"

/* Helpers defined in t_utils.c and the world module */
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void CM_SetupTestPathmap(uint32_t width, uint32_t height, uint8_t const *cells);
void CM_SetupTestWorldBounds(box2_t const *bounds);

#define RING_TEST_CELLS 80 // pathing cells per side; 31 rings around cell 40 stay inside the map
#define RING_TEST_ORIGIN -1280.0f // world units; a map minimum off zero, so the cell grid is the map's, not the world's

static uint8_t ring_pathmap[RING_TEST_CELLS * RING_TEST_CELLS];

/* An open 80x80-cell map whose cell (cx, cy) spans origin + 32 * (cx, cy) up to the next cell. */
static void ring_world(void) {
    memset(ring_pathmap, 0, sizeof(ring_pathmap));
    CM_SetupTestPathmap(RING_TEST_CELLS, RING_TEST_CELLS, ring_pathmap);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { RING_TEST_ORIGIN, RING_TEST_ORIGIN }, .max = { -RING_TEST_ORIGIN, -RING_TEST_ORIGIN }));
}

static void ring_block(int cx, int cy) {
    ring_pathmap[cy * RING_TEST_CELLS + cx] = CM_PATHING_UNWALKABLE;
}

/* Blocks every cell at most `rings` cells from (cx, cy) in x or in y, the point's own cell included. */
static void ring_block_square(int cx, int cy, int rings) {
    for (int y = cy - rings; y <= cy + rings; y++)
        for (int x = cx - rings; x <= cx + rings; x++) ring_block(x, y);
    CM_SetupTestPathmap(RING_TEST_CELLS, RING_TEST_CELLS, ring_pathmap);
}

/* A mover without a collision radius tests single cells, so each blocked cell decides one candidate. */
static edict_t *ring_mover(void) {
    edict_t *mover;
    reset_entities();
    setup_test_world();
    ring_world();
    mover = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 0.0f, 0.0f);
    mover->s.model = 1;
    mover->collision = 0.0f;
    return mover;
}

static float cell_center(int cell) { return RING_TEST_ORIGIN + ((float)cell + 0.5f) * 32.0f; }

/* A free requested point is kept as it is, off the cell grid. */
TEST(wc3_createunit_ring, free_point_is_kept_exactly) {
    edict_t *mover = ring_mover();
    vec2_t const requested = { 13.0f, -7.0f };
    vec2_t out;

    T_ASSERT(G_FindUnitUnstuckPosition(mover, &requested, &out));
    T_FEQ(out.x, 13.0f, 0.001f);
    T_FEQ(out.y, -7.0f, 0.001f);
}

/* The first ring is walked east along its south row, north along its east column, west along its north row and south
 * along its west column. With only its last two cells free the search takes the earlier one, the north-west corner,
 * not the closer west cell after it nor anything in the second ring. */
TEST(wc3_createunit_ring, first_ring_is_walked_counter_clockwise) {
    edict_t *mover = ring_mover();
    vec2_t const requested = { cell_center(40) + 5.0f, cell_center(40) - 3.0f };
    vec2_t out;

    ring_block_square(40, 40, 1);
    ring_pathmap[41 * RING_TEST_CELLS + 39] = 0; /* (39, 41): the ring's north-west corner, 6th of 8 */
    ring_pathmap[40 * RING_TEST_CELLS + 39] = 0; /* (39, 40): west of the point, 7th of 8 */
    CM_SetupTestPathmap(RING_TEST_CELLS, RING_TEST_CELLS, ring_pathmap);
    T_ASSERT(G_FindUnitUnstuckPosition(mover, &requested, &out));
    T_FEQ(out.x, cell_center(39), 0.001f);
    T_FEQ(out.y, cell_center(41), 0.001f);

    ring_pathmap[41 * RING_TEST_CELLS + 39] = CM_PATHING_UNWALKABLE;
    CM_SetupTestPathmap(RING_TEST_CELLS, RING_TEST_CELLS, ring_pathmap);
    T_ASSERT(G_FindUnitUnstuckPosition(mover, &requested, &out));
    T_FEQ(out.x, cell_center(39), 0.001f);
    T_FEQ(out.y, cell_center(40), 0.001f);
}

/* The 31st ring, 31 cells (992 units) out, is still searched; its first cell is east of its south-west corner. Past
 * it the unit keeps the requested point, as 1.29.2 creates it overlapping. */
TEST(wc3_createunit_ring, search_reaches_the_31st_ring_and_no_further) {
    edict_t *mover = ring_mover();
    vec2_t const requested = { cell_center(40), cell_center(40) };
    vec2_t out;

    ring_block_square(40, 40, 30);
    T_ASSERT(G_FindUnitUnstuckPosition(mover, &requested, &out));
    T_FEQ(out.x, cell_center(10), 0.001f);
    T_FEQ(out.y, cell_center(9), 0.001f);

    ring_block_square(40, 40, 31);
    T_ASSERT(!G_FindUnitUnstuckPosition(mover, &requested, &out));
    T_FEQ(out.x, requested.x, 0.001f);
    T_FEQ(out.y, requested.y, 0.001f);
}

#endif /* BZ_TESTS */
