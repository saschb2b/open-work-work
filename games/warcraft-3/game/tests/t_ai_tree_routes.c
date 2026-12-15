#ifdef BZ_TESTS
#include "t_utils.h"

/* #1296. The same twelve 640-unit offsets as the startup test, first HarvestWood at three
 * seconds. Moving the hall and all trees together changes which routes tie. */
static float const atr_ring[][2] = {{384,512}, {-640,0}, {512,-384}, {0,640}, {-384,-512}, {640,0},
                                    {-512,384}, {384,-512}, {0,-640}, {-512,-384}, {512,384}, {-384,512}};

static void atr_later(float const spots[][2], uint32_t count, uint32_t const *want) {
    test_wood_passes(MAKE(testWood_t, spots, count, 3000, false, NULL), MAKE(vec2_t, 0, 0), want);
}

TEST(wc3_ai_tree_routes, later_search_replaces_two_diagonals) {
    static uint32_t const want[] = {8,9,4,10,2,1,5,11,8,9};
    atr_later(atr_ring, 12, want);
    test_wood_passes(MAKE(testWood_t, atr_ring, 12, 3000, false, NULL), MAKE(vec2_t, 256, 256), want);
}

TEST(wc3_ai_tree_routes, translating_the_town_changes_the_ties) {
    static uint32_t const step[] = {8,9,4,7,2,1,5,6,8,9}, two[] = {4,8,11,9,2,1,5,10,4,8};
    testWood_t const run = { .spots = atr_ring, .count = 12, .delay = 3000 };
    test_wood_passes(run, MAKE(vec2_t, 64, 64), step);
    test_wood_passes(run, MAKE(vec2_t, 128, 128), two);
}

/* The AI runs at zero with no Peasants. The first ten arrive before the one-second pass. */
TEST(wc3_ai_tree_routes, a_pass_without_workers_keeps_the_startup_list) {
    static uint32_t const want[] = {8,9,4,7,2,1,5,6,8,9};
    test_wood_passes(MAKE(testWood_t, atr_ring, 12, 1000, true, NULL), MAKE(vec2_t, 0, 0), want);
}

/* treectlring8a and treectlring. Include the Gold Mine's solid core. Without it
 * the first trip across that corner is longer and the south tree wins the eight-tree ring. */
TEST(wc3_ai_tree_routes, translated_rings_change_the_leading_tree) {
    static float const eight[][2] = {{0,640}, {512,-384}, {-640,0}, {384,512},
                                     {0,-640}, {-512,384}, {640,0}, {-384,-512}};
    static uint32_t const a[] = {3,7,1,2,6,5,0,4,3,7}, b[] = {0,9,4,7,2,1,5,6,0,9};
    vec2_t const offset = {192,-192}, mine = {512,576};
    test_wood_passes(MAKE(testWood_t, eight, 8, 0, false, &mine), offset, a);
    test_wood_passes(MAKE(testWood_t, atr_ring, 12, 0, false, &mine), offset, b);
}

/* No cutoff tie. The two farthest trees exchange places compared with the startup list. */
TEST(wc3_ai_tree_routes, later_search_can_choose_a_farther_tree_first) {
    static float const spots[][2] = {{-896,0}, {0,-640}, {-576,-576}, {704,-192}, {-768,320}, {320,-768},
                                    {-1024,-320}, {896,-512}};
    static uint32_t const want[] = {1,3,2,5,4,0,6,7,1,3};
    atr_later(spots, 8, want);
}

/* At startup only cells restored by earlier probes have joined the route map. A fully
 * occupied map and a permanently empty one both give the wrong order in these controls. */
TEST(wc3_ai_tree_routes, startup_search_restores_each_footprint) {
    static float const stand[][2] = {{704,-256}, {448,1024}, {768,512}, {-384,-192},
                                     {0,-512}, {768,0}, {-320,-320}, {1152,128}};
    static float const overlap[][2] = {{-512,576}, {0,-640}, {384,-256}, {384,896}, {-704,448}, {-896,-64},
                                       {704,0}, {-384,576}, {384,832}, {960,-256}, {-576,448}, {-128,768}};
    static uint32_t const a[] = {6,3,4,0,5,2,1,7,6,3}, b[] = {2,1,6,7,10,11,0,4,2,1};
    test_tree_orders(stand, a, 10);
    test_twelve_trees(overlap, b);
}

/* A dense stand on one side of the hall. The same layout at startup and after a wait
 * changes both the order and which eight trees are selected. */
TEST(wc3_ai_tree_routes, placed_trees_also_join_the_grid_during_startup) {
    static float const grove[][2] = {{-512,-576}, {-768,576}, {-768,-448}, {-320,-192}, {-832,576}, {-320,512},
                                     {-896,-512}, {-640,0}, {-640,-384}, {-896,-384}, {-448,-320}, {-320,-128}};
    static uint32_t const first[] = {11,3,10,5,7,0,8,2,11,3}, later[] = {11,3,5,10,7,8,0,1,11,3};
    test_placed_trees(grove, first);
    atr_later(grove, 12, later);
}

/* Plunder Isle's north-east start (3776,4928) reduced by whole 512-unit tiles.
 * The refill resumes at slot six. Here T6 comes before T3, unlike the zero-origin control. */
TEST(wc3_ai_tree_routes, a_refill_keeps_the_cursor_and_recomputes_routes) {
    static uint32_t const second[] = {4, 7, 6, 8, 1, 9, 5, 2};
    test_tree_refill(MAKE(vec2_t, 192, -192), true, second);
}
#endif
