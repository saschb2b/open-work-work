#ifdef BZ_TESTS
#include "t_utils.h"

/* #1296. Ten smart orders at time zero with all trees exactly 640 from the hall. */
TEST(wc3_ai_tree_ties, eight_equidistant_trees) {
    static float const spots[8][2] = {{0,640}, {512,-384}, {-640,0}, {384,512},
                                      {0,-640}, {-512,384}, {640,0}, {-384,-512}};
    static uint32_t const want[] = {4,7,1,2,6,5,0,3,4,7};
    test_tree_orders(spots, want, 10);
}

/* The first tree created fell outside the eight slots. Two of the last four made the list. */
TEST(wc3_ai_tree_ties, the_first_eight_of_twelve_take_turns) {
    static float const spots[][2] = {{384,512}, {-640,0}, {512,-384}, {0,640}, {-384,-512}, {640,0},
                                     {-512,384}, {384,-512}, {0,-640}, {-512,-384}, {512,384}, {-384,512}};
    static uint32_t const want[] = {8,9,4,7,2,1,5,6,8,9};
    test_twelve_trees(spots, want);
}

/* Swapping creation order reverses a pair inside a cell. Across the row boundary the south tree wins. */
TEST(wc3_ai_tree_ties, newest_first_only_within_a_cell) {
    static uint32_t const newest[] = {1,0,1,0,1,0,1,0,1,0}, oldest[] = {0,1,0,1,0,1,0,1,0,1};
    static float const pairs[][2][2] = {{{320,448}, {448,320}}, {{448,320}, {320,448}},
                                        {{512,384}, {384,512}}, {{384,512}, {512,384}}};
    float spots[8][2] = {{0,0}, {0,0}, {2048,0}, {2048,128}, {2048,256}, {2048,384}, {2048,512}, {2048,640}};
    FOR_LOOP(i, 4) {
        memcpy(spots, pairs[i], sizeof(pairs[i]));
        test_tree_orders(spots, i == 2 ? oldest : newest, 10);
    }
}
#endif
