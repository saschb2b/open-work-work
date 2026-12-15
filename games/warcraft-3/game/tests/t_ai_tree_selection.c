#ifdef BZ_TESTS
#include "t_utils.h"

/* #1296. The four inner trees exchange places with the occupants of the first four slots.
 * The outer trees therefore no longer occur in enumeration order, even with no ninth tree. */
TEST(wc3_ai_tree_selection, inner_trees_swap_with_the_outer_slots) {
    static float const axis[][2] = {{384,0}, {-384,0}, {0,384}, {0,-384}, {448,0}, {-448,0}, {0,448}, {0,-448}};
    static float const next[][2] = {{448,0}, {-448,0}, {0,448}, {0,-448}, {512,0}, {-512,0}, {0,512}, {0,-512}};
    static uint32_t const a[] = {3,1,0,2,4,5,6,7,3,1}, b[] = {3,1,0,2,5,4,7,6,3,1};
    test_tree_orders(axis, a, 10);
    test_tree_orders(next, b, 10);
}

/* A closer tree arriving after slot eight replaces the first farthest. At the same distance
 * it cannot evict an occupant. The two runs reach the same five inner targets in different slots. */
TEST(wc3_ai_tree_selection, first_farthest_slot_loses_a_tie_at_the_cutoff) {
    static float const seven[][2] = {{0,-640}, {-512,-384}, {-384,-512}, {384,-512}, {512,-384}, {-640,0},
                                     {640,0}, {320,0}, {384,0}, {448,0}, {512,0}, {576,0}};
    static float const five[][2] = {{0,-640}, {-512,-384}, {-384,-512}, {384,-512}, {512,-384}, {320,0},
                                    {384,0}, {448,0}, {512,0}, {576,0}, {704,0}, {768,0}};
    static uint32_t const a[] = {7,8,9,10,11,5,3,4,7,8}, b[] = {5,6,7,8,9,1,3,4,5,6};
    test_twelve_trees(seven, a);
    test_twelve_trees(five, b);
}
#endif
