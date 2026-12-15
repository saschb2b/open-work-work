#ifdef BZ_TESTS
#include "t_utils.h"

/* #1513. The Scout Tower and Farm use the same path texture. Only the tower has a
 * placement buffer. Move the blocker across the same ShiftTownSpot in both runs. */
TEST(wc3_bot_site_clearance, the_placement_buffer_is_separate_from_the_solid_footprint) {
    uint32_t const tower = MAKEFOURCC('h','w','t','w'), farm = MAKEFOURCC('h','h','o','u');
    vec2_t const wide[] = {{-320,1792}, {320,1792}}, ordinary[] = {{-64,1792}, {0,1792}};
    vec2_t const together[] = {{0,1792}, {0,1792}};
    test_build_buffer(tower, farm, wide);
    test_build_buffer(farm, farm, ordinary);
    test_build_buffer(tower, tower, together);
}

/* A different request changes the snap. The buffer belongs to the standing building. */
TEST(wc3_bot_site_clearance, an_altar_uses_the_standing_buildings_radius) {
    uint32_t const altar = MAKEFOURCC('h','a','l','t'), farm = MAKEFOURCC('h','h','o','u');
    vec2_t const ordinary[] = {{-32,1824}, {32,1824}}, factory[] = {{-192,1792}, {192,1792}};
    test_build_buffer(farm, altar, ordinary);
    test_build_buffer(altar, farm, factory);
}
#endif
