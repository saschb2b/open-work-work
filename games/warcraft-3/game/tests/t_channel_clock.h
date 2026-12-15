#ifndef T_CHANNEL_CLOCK_H
#define T_CHANNEL_CLOCK_H
#ifdef BZ_TESTS

#include "t_utils.h"

/* Isolate the damage callbacks in fixtures that drive the area thinker's
 * membership, presentation and termination explicitly. No unit AI or regen. */
static inline void channel_test_ticks(uint32_t count) {
    FOR_LOOP(i, count) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunTimers();
    }
}

#endif
#endif
