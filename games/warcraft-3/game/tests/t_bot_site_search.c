#ifdef BZ_TESTS
#include "t_utils.h"

/* #1513, fbA and fbAlong. The same first two northern sites were chosen whether the AI ordered
 * the first six Farms itself or found them already complete. */
static vec2_t const bss_sites[] = {
    {0,512}, {512,64}, {-192,768}, {768,64}, {512,-256}, {768,-256},
    {-320,1024}, {-64,1024}, {-512,512}, {1024,256}, {1024,512}, {1024,-64},
    {192,1088}, {448,1088}, {704,1088}, {-576,192}
};

TEST(wc3_bot_site_search, first_nine_farms) {
    test_farm_orders(bss_sites, MAKE(testFarms_t, .count = 9));
}

TEST(wc3_bot_site_search, search_past_six_finished_farms) {
    test_farm_orders(bss_sites, MAKE(testFarms_t, .placed = 6, .count = 16));
}

/* Blocking all competing footprints brings the deferred diagonal back into consideration. */
TEST(wc3_bot_site_search, the_only_buildable_site_can_be_outside_the_route_budget) {
    test_only_farm(bss_sites, MAKE(vec2_t, -448, 1024));
    test_only_farm(bss_sites, MAKE(vec2_t, -320, 1024));
}

/* The skipped diagonal is a legal building site. Shifting the search onto it takes it,
 * as does moving the Farm nearer the hall by one step east or south (fbAy1, fbAy2). */
TEST(wc3_bot_site_search, the_diagonal_is_buildable) {
    vec2_t sites[7];
    memcpy(sites, bss_sites, sizeof(sites));
    sites[6] = MAKE(vec2_t, -448, 1024);
    test_farm_orders(sites, MAKE(testFarms_t, 6, 7, &sites[6]));
    sites[0] = MAKE(vec2_t, 64, 512);
    test_farm_orders(sites, MAKE(testFarms_t, 6, 7, NULL));
    sites[0] = MAKE(vec2_t, 0, 448);
    test_farm_orders(sites, MAKE(testFarms_t, 6, 7, NULL));
}

/* Keep the worker and the buildings still. Shifting the centre changes the search on
 * all four sides of the town, even when both centres snap to the very same Farm site. */
TEST(wc3_bot_site_search, routes_start_at_the_shifted_town_spot) {
    static vec2_t const center[] = {{192,160},{256,160},{256,192},{256,224},{256,320},{256,384}};
    static vec2_t const next[] = {{-512,576},{-384,-576},{-128,-576},{1024,192},{-384,1024},{-384,1024}};
    vec2_t sites[7];
    memcpy(sites, bss_sites, sizeof(sites));
    FOR_LOOP(i, sizeof(center) / sizeof(*center)) {
        sites[6] = next[i];
        test_farm_orders(sites, MAKE(testFarms_t, 6, 7, &center[i]));
    }
}
#endif
