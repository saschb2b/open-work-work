#ifdef BZ_TESTS
/* #969. Wintermaul DV 4's left lane stood for good at its first turn: the leader was stuck against the lane's edge,
 * and the zero-collision walkers behind closed up on it (move_partial_step) until its slide ring was full. A walker
 * behind an ally pinned that long steps round it as before. Reuses t_move_overtake_yield.c's scene. */
#include "test.h"
#include "t_utils.h"
#include "t_move_overtake_yield.h"
#include "../g_local.h"

TEST(wc3_zero_collision_pinned, a_follower_steps_round_a_pinned_leader) {
    /* The follower first, so it thinks before the leader each tick and sees how long the leader has been held. */
    oyUnit_t const pair[] = {
        { "hfoo", -1064, 16, 1008, 16, 200, 0 },
        { "hfoo", -1000, 16, 1008, 16, 200, 0 },
    };
    edict_t *ents[2];
    if (!oy_setup(pair, ents)) return;
    vec2_t const held = ents[1]->s.origin2;
    /* Spawning keeps them a cell apart; start the follower in contact behind the leader, as in the packed lane. */
    ents[0]->s.origin2 = MAKE(vec2_t, held.x - 20, held.y);
    gi.LinkEntity(ents[0]);
    FOR_LOOP(tick, 60) {
        oy_frame();
        /* The leader keeps its order but cannot move, as against the lane's edge; it counts itself blocked. */
        ents[1]->s.origin2 = held;
        gi.LinkEntity(ents[1]);
    }
    T_ASSERT(ents[0]->s.origin2.x > held.x + 32);
}
#endif
