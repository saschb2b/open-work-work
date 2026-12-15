#ifdef BZ_TESTS
#include "t_utils.h"

/* Heights interpolate the W3E quarter-units before rounding, as on the Lost Temple probe's slope and flat ground. */
TEST(wc3_jass_terrain_queries, location_z_preserves_fractional_height) {
    setup_test_world();
    war3mapVertex_t *vertices = world.map->vertices;
    vertices[0] = vertices[1] = (war3mapVertex_t){ .accurate_height = 8468, .level = 3 };
    vertices[world.map->width] = vertices[world.map->width + 1] =
        (war3mapVertex_t){ .accurate_height = 8190, .level = 3 };
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(GetLocationZ(Location(77.0, 128.0)) == 127.5, \"flat ground keeps its half unit\")\n"
        "  call BJassAssert(RAbsBJ(GetLocationZ(Location(77.0, 71.0)) - 158.449) < 0.001, \"slope keeps fractions\")\n"
        "endfunction\n"));
}

/* The tile rawcode and ground variation come from the nearest loaded corner, not its cliff variation. */
TEST(wc3_jass_terrain_queries, type_and_variance_read_the_nearest_corner) {
    uint32_t grounds[] = { MAKEFOURCC('Y','h','d','g'), MAKEFOURCC('Y','s','q','d'), MAKEFOURCC('L','d','r','g') };
    setup_test_world();
    war3mapVertex_t *vertices = world.map->vertices;
    world.map->grounds = grounds;
    world.map->num_grounds = sizeof(grounds) / sizeof(*grounds);
    vertices[0] = (war3mapVertex_t){ .ground = 0, .groundVariation = 2, .cliffVariation = 1, .level = 2 };
    vertices[1] = (war3mapVertex_t){ .ground = 2, .groundVariation = 9, .cliffVariation = 2, .level = 2 };
    vertices[world.map->width + 1] =
        (war3mapVertex_t){ .ground = 1, .groundVariation = 17, .cliffVariation = 2, .level = 3 };
    bool ok = run_test_jass(
        "native GetTerrainType takes real x, real y returns integer\n"
        "native GetTerrainVariance takes real x, real y returns integer\n"
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(GetTerrainType(63.0, 63.0) == 'Yhdg', \"southwest corner type\")\n"
        "  call BJassAssert(GetTerrainType(64.0, 63.0) == 'Ldrg', \"east corner at the x midpoint\")\n"
        "  call BJassAssert(GetTerrainType(77.0, 71.0) == 1500737892, \"northeast corner as a script rawcode\")\n"
        "  call BJassAssert(GetTerrainVariance(77.0, 71.0) == 17, \"northeast ground variation\")\n"
        "  call BJassAssert(GetTerrainVariance(77.0, 63.0) == 9, \"east ground variation\")\n"
        "  call BJassAssert(GetTerrainCliffLevel(77.0, 71.0) == 3, \"cliff level still follows that corner\")\n"
        "endfunction\n");
    world.map->grounds = NULL;
    world.map->num_grounds = 0;
    T_ASSERT(ok);
}
#endif
