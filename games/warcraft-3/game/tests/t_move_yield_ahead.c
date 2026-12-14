#ifdef BZ_TESTS
/* #969. Reuse the two-walker fixture in t_move_overtake_yield.c. With collision zero, 1.29.2's
 * slower walker already stands about 64 units ahead, well before the pair touches. */
#include "test.h"
#include "t_utils.h"
#include "t_move_overtake_yield.h"
#include "../g_local.h"

TEST(wc3_move_yield_ahead, a_slower_walker_stands_before_contact) {
    /* A 200-speed walker gains 5 per tick. The five 1.29.2 samples span 59..64. */
    for (int gap = 128; gap <= 160; gap += 8)
        T_FEQ(mya_gap(gap, 0, 200), 62, 6);
}

TEST(wc3_move_yield_ahead, a_clear_lane_or_matching_speed_does_not_stop_the_leader) {
    T_FEQ(mya_gap(128, 32, 200), -1, 0.1f);
    T_FEQ(mya_gap(64, 0, 150), -1, 0.1f);
}
#endif
