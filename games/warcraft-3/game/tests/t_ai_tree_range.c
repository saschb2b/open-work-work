#ifdef BZ_TESTS
#include "t_utils.h"

/* #1296, flat map, 1.29.2. The two nearest grid distances either side of 1200 are 1195.6 and 1202.5.
 * The ten Peasants alternate between the two inside trees even with six more to fill the list. */
TEST(wc3_ai_tree_range, only_trees_in_the_town_circle_take_turns) {
    static float const edge[8][2] = {{0,1152}, {320,1152}, {512,1088}, {-640,1024},
                                     {-1216,0}, {1216,0}, {0,-1216}, {-960,-960}};
    static uint32_t const want[] = {0,1,0,1,0,1,0,1,0,1};
    test_tree_orders(edge, want, 10);
}

/* With no local trees, HarvestWood issued no orders even though the same workers had a clear walk east. */
TEST(wc3_ai_tree_range, a_distant_forest_leaves_the_workers_idle) {
    static float const far[8][2] = {{2048,0}, {2304,0}, {2560,0}, {2816,0},
                                    {2048,256}, {2304,256}, {2560,256}, {2816,256}};
    test_tree_orders(far, NULL, 0);
}

/* Hard and Master play a script of ours (#3397), and their workers go on to the next trees: the one in the circle, then the two
 * within 2000, and none of the five behind them. */
TEST(wc3_ai_tree_range, our_own_computers_go_on_to_the_next_trees) {
    static float const stand[8][2] = {{0,1152}, {0,-1408}, {-1600,0}, {2016,0}, {2016,256}, {2016,512}, {2016,-256}, {2016,-512}};
    static uint32_t const want[] = {0,1,2,0,1,2,0,1,2,0};
    bot_t *bot = level.bots + 2;
    strlcpy(bot->script, "Scripts\\OpenWorkWork.ai", sizeof(bot->script));
    test_tree_orders(stand, want, 10); /* its end stops the computer, which clears the name */
}
#endif
