#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "games/warcraft-3/common/terrain.h"

bool run_test_jass(cstring_t src);
void setup_test_world(void);

/* Wintermaul DV 4's level 2 and 1 corners at x=4992 and 5120 translated to 512 and 640 (#1076).
 * A distinct row above them checks that the native uses the same nearest-corner rule on both axes. */
TEST(wc3_jass_cliff_corner, changes_level_at_half_a_tile) {
    setup_test_world();
    war3mapVertex_t *vertices = (war3mapVertex_t *)world.map->vertices;
    vertices[3 * world.map->width + 4].level = 2;
    vertices[3 * world.map->width + 5].level = 1;
    vertices[4 * world.map->width + 4].level = 3;
    T_EQ(CM_GetCliffLevelAtPoint(576, 400), 2);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(GetTerrainCliffLevel(560., 400.) == 2, \"48 east\")\n"
        "  call BJassAssert(GetTerrainCliffLevel(576., 400.) == 1, \"64 east at midpoint\")\n"
        "  call BJassAssert(GetTerrainCliffLevel(624., 400.) == 1, \"16 west of lower corner\")\n"
        "  call BJassAssert(GetTerrainCliffLevel(640., 400.) == 1, \"lower corner\")\n"
        "  call BJassAssert(GetTerrainCliffLevel(512., 464.) == 3, \"80 north\")\n"
        "endfunction\n"));
}
#endif
