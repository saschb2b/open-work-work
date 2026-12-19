#ifdef BZ_TESTS
#include "t_utils.h"

/* #2725. Stands of 1.29.2's refill probe (tree-refill.j on a flat map, the hall at the origin): eight Peasants, then
 * some trees gone, others new and eight more Peasants a second later. Numbers are places in `spots`, from zero. */

/* Both newcomers are ranked among the survivors, which keep their old trips. A fresh ranking gave 7 after 9. */
TEST(wc3_ai_tree_refill, survivors_keep_their_trips) {
    static float const spots[][2] = {{-576,-832}, {-64,-640}, {832,448}, {-256,-704}, {448,640}, {-704,192},
                                     {-256,640}, {896,-192}, {64,-1024}, {576,-704}};
    static uint32_t const first[] = {1,6,5,3,4,7,2,0}, second[] = {1,6,3,4,7,9,8,0};
    test_tree_refills(MAKE(testRefill_t, spots, 8, 10, 1 << 2 | 1 << 5), first, second);
}

/* Three newcomers for one gone tree. The last also takes the place of the farthest survivor, the one at (-1024,-128). */
TEST(wc3_ai_tree_refill, a_nearer_newcomer_also_displaces_a_survivor) {
    static float const spots[][2] = {{448,128}, {-960,192}, {-384,192}, {256,-704}, {-1024,-128}, {512,-832},
                                     {0,-832}, {320,896}, {832,-512}, {-384,-512}, {960,64}};
    static uint32_t const first[] = {2,0,3,6,7,1,5,4}, second[] = {0,9,3,6,7,1,10,5};
    test_tree_refills(MAKE(testRefill_t, spots, 8, 11, 1 << 2), first, second);
}

/* Two newcomers for four gone trees. The two slots left over keep their place in the turn. */
TEST(wc3_ai_tree_refill, slots_left_over_are_skipped) {
    static float const spots[][2] = {{64,-1088}, {576,-640}, {-960,-320}, {-128,576}, {-448,-640}, {704,-448},
                                     {-128,-448}, {-704,640}, {832,192}, {-704,-256}};
    static uint32_t const first[] = {6,3,4,5,1,7,2,0}, second[] = {3,9,4,8,1,2,3,9};
    test_tree_refills(MAKE(testRefill_t, spots, 8, 10, 1 << 0 | 1 << 5 | 1 << 6 | 1 << 7), first, second);
}

/* A wood of eighteen. Trees that missed the first list join the refill beside the new ones. */
TEST(wc3_ai_tree_refill, a_crowded_stand_fills_from_the_trees_left_out) {
    static float const spots[][2] = {{-512,640}, {-576,512}, {-704,-704}, {832,0}, {64,1024}, {-192,576}, {-576,-704},
                                     {-1024,-320}, {512,-960}, {-64,832}, {-192,-512}, {192,-960}, {-320,-704},
                                     {576,576}, {128,-640}, {0,-1024}, {1024,-320}, {640,-576}, {768,320}, {448,832},
                                     {832,704}};
    static uint32_t const first[] = {10,5,14,1,13,12,3,9}, second[] = {5,14,1,13,12,18,3,9};
    test_tree_refills(MAKE(testRefill_t, spots, 18, 21, 1 << 6 | 1 << 10 | 1 << 15), first, second);
}

/* Four trees leave four slots free. Those sort first, so the turn is back at the first slot after eight workers, and
 * the two newcomers join although no tree is gone. The old list took them only after a death. */
TEST(wc3_ai_tree_refill, a_short_list_takes_new_trees_without_a_death) {
    static float const spots[][2] = {{768,-128}, {-896,-448}, {-640,384}, {-704,-128}, {576,0}, {-384,448}};
    static uint32_t const first[] = {3,0,2,1,3,0,2,1}, second[] = {4,5,3,0,2,1,4,5};
    test_tree_refills(MAKE(testRefill_t, spots, 4, 6, 0), first, second);
}
#endif
