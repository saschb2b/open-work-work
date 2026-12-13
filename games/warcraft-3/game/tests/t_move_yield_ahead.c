#ifdef BZ_TESTS
/* #969. Reuse the two-walker fixture in t_move_overtake_yield.c. With collision zero, 1.29.2's
 * slower walker already stands about 64 units ahead, well before the pair touches. */
#include "test.h"
#include "../g_local.h"

/* Separation at the last moving sample before the lead walker first stands. Both are still far from arrival. */
static float mya_gap(float gap, float offset, float speed) {
    oyUnit_t const pair[] = {
        { "hfoo", -1024 + gap, 16, 1808, 16, 150, 0 },
        { "hfoo", -1024, 16 + offset, 1808, 16 + offset, speed, 0 },
    };
    edict_t *ents[2];
    if (!oy_setup(pair, ents))
        return -1;
    for (int tick = 0; tick < 35; tick++) {
        float const x = ents[0]->s.origin2.x, ahead = x - ents[1]->s.origin2.x;
        oy_frame();
        if (tick > 1 && x == ents[0]->s.origin2.x)
            return ahead;
    }
    return -1;
}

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
