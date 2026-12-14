#ifdef BZ_TESTS
/*
 * Where CreateUnit puts a structure, measured in 1.29.2 on a flat map (tools/parity/probes/structure.j,
 * docs/games/warcraft-3/create-structure-snap.md). The centre is truncated toward zero to the 64 grid, then moved 32
 * further from zero on an axis whose footprint is an odd number of 64-unit steps wide. A footprint over unbuildable
 * cells or a ground unit walks rings of 64-unit steps round that centre in the order of the unit free-spot search and
 * takes the first clear one. Open Work Work put the structure exactly where it was asked (#684).
 */
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);
void setup_test_pathmap(uint32_t width, uint32_t height, uint8_t const *cells);
void CM_SetupTestWorldBounds(box2_t const *bounds);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);

#include "t_create_structure_snap.h"

/* Measured pairs: the flat probe's grid and zero scenes, and two of Lost Temple's 24 structures (route probe s6). The
 * map has no Blight, so the Ziggurat fits nowhere and keeps its snapped centre, as it did in 1.29.2. */
TEST(wc3_create_structure_snap, centre_snaps_to_the_64_grid) {
    cssFix_t f = css_install();
    CSS_AT(CSS_FARM, -1016.0f, -1016.0f, -960.0f, -960.0f);
    CSS_AT(CSS_FARM, 1087.0f, 1024.0f, 1024.0f, 1024.0f);
    CSS_AT(CSS_FARM, 1024.0f, 1087.0f, 1024.0f, 1024.0f);
    CSS_AT(CSS_FARM, 8.0f, -8.0f, 0.0f, 0.0f);
    CSS_AT(CSS_FARM, -0.5f, 0.5f, 0.0f, 0.0f);
    CSS_AT(CSS_FARM, -3560.0f, -3256.0f, -3520.0f, -3200.0f);
    CSS_AT(CSS_ZIG, -1024.0f, -1024.0f, -1056.0f, -1056.0f);
    CSS_AT(CSS_ZIG, -961.0f, -961.0f, -992.0f, -992.0f);
    CSS_AT(CSS_ZIG, 1087.0f, 1024.0f, 1056.0f, 1056.0f);
    CSS_AT(CSS_ZIG, 8.0f, -8.0f, 32.0f, -32.0f);
    CSS_AT(CSS_ZIG, -0.5f, 0.5f, -32.0f, 32.0f);
    CSS_AT(CSS_ZIG, 0.0f, 0.0f, 32.0f, 32.0f);
    CSS_AT(CSS_ZIG, -3152.0f, -2928.0f, -3168.0f, -2912.0f);
    CSS_AT(CSS_MILL, 1048.0f, 1063.0f, 1056.0f, 1056.0f);
    css_restore(f);
}

/* An unbuildable patch beside the snapped footprint sends it round the rings of 64-unit steps, first clear spot first:
 * (0, -64), (64, -64), (64, 0), (64, 64), (0, 64), (-64, 64), (-64, 0), (-64, -64), then the next ring from (-64, -128).
 * The patches are walkable, so unbuildable alone moves it. */
TEST(wc3_create_structure_snap, unbuildable_ground_moves_it_round_the_rings) {
    static struct { uint32_t type; float px, py, ex, ey; } const rows[] = {
        { CSS_FARM, 32.0f, -64.0f, -64.0f, 64.0f },
        { CSS_FARM, -160.0f, -64.0f, 64.0f, -64.0f },
        { CSS_FARM, -64.0f, 32.0f, 0.0f, -64.0f },
        { CSS_FARM, -64.0f, -160.0f, 64.0f, 64.0f },
        { CSS_FARM, -64.0f, -64.0f, -64.0f, -128.0f },
        { CSS_FARM, 32.0f, 32.0f, 0.0f, -64.0f },
        { CSS_MILL, 96.0f, -64.0f, -96.0f, 160.0f },
        { CSS_MILL, -256.0f, -64.0f, 32.0f, 32.0f },
        { CSS_MILL, -64.0f, 96.0f, -32.0f, -96.0f },
        { CSS_MILL, -64.0f, -64.0f, 224.0f, -160.0f },
    };
    cssFix_t f = css_install();
    FOR_LOOP(i, sizeof(rows) / sizeof(rows[0])) {
        css_patch(rows[i].px, rows[i].py, WC3_PATH_UNBUILDABLE);
        CSS_AT(rows[i].type, 0.0f, 0.0f, rows[i].ex, rows[i].ey);
        css_patch(rows[i].px, rows[i].py, 0);
    }
    css_restore(f);
}

/* Unwalkable but buildable ground under the whole footprint keeps it in place, as in 1.29.2. */
TEST(wc3_create_structure_snap, unwalkable_ground_alone_keeps_it) {
    cssFix_t f = css_install();
    css_patch(-64.0f, -64.0f, WC3_PATH_UNWALKABLE);
    CSS_AT(CSS_FARM, 0.0f, 0.0f, 0.0f, 0.0f);
    css_restore(f);
}

/* A structure that requires Blight goes to the first spot on the rings whose footprint is all Blight. In 1.29.2 a
 * Ziggurat asked for at (8, -8) went to (1056, 992), on the Blight an earlier Ziggurat at (1056, 1056) had left: its
 * first step, terrain corner (1024, 1024), which reads blighted over the four tiles round it, x and y 896 to 1152
 * (#932). A Farm, which requires nothing, keeps (0, 0). */
TEST(wc3_create_structure_snap, a_blight_structure_goes_to_blight) {
    cssFix_t f = css_install();
    G_SetBlightPoint(&MAKE(vec2_t, 1024.0f, 1024.0f), true);
    CSS_AT(CSS_ZIG, 8.0f, -8.0f, 1056.0f, 992.0f);
    CSS_AT(CSS_FARM, 8.0f, -8.0f, 0.0f, 0.0f);
    css_restore(f);
}

/* Another structure's footprint and a ground unit's collision circle block; footprints that only touch and a flyer do
 * not. The Footman (collision 31) at x 90 reaches 5 into the Farm's footprint, at x 100 it stays 5 outside. */
TEST(wc3_create_structure_snap, structures_and_ground_units_block_flyers_do_not) {
    cssFix_t f = css_install();
    vec2_t const first = css_create(CSS_FARM, 0.0f, 0.0f, true);
    edict_t *foot, *bird;

    T_FEQ(first.x, 0.0f, CSS_EPS); T_FEQ(first.y, 0.0f, CSS_EPS);
    CSS_AT(CSS_FARM, 64.0f, 0.0f, 128.0f, -64.0f);
    CSS_AT(CSS_FARM, 128.0f, 0.0f, 128.0f, 0.0f);
    reset_entities();
    css_publish();
    foot = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 100.0f, 0.0f);
    foot->svflags |= SVF_MONSTER, foot->collision = 31.0f, foot->s.model = 1;
    gi.LinkEntity(foot);
    CSS_AT(CSS_FARM, 0.0f, 0.0f, 0.0f, 0.0f);
    foot->s.origin2.x = foot->s.origin.x = 90.0f;
    gi.LinkEntity(foot);
    CSS_AT(CSS_FARM, 0.0f, 0.0f, -64.0f, 64.0f);
    G_FreeEdict(foot);
    bird = alloc_test_unit(MAKEFOURCC('h','g','r','y'), 0.0f, 0.0f);
    bird->svflags |= SVF_MONSTER, bird->aiflags |= AI_FLYING, bird->collision = 8.0f, bird->s.model = 1;
    gi.LinkEntity(bird);
    CSS_AT(CSS_FARM, 0.0f, 0.0f, 0.0f, 0.0f);
    css_restore(f);
}
#endif
