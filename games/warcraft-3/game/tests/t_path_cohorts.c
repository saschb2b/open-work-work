#ifdef BZ_TESTS
/* #1228. Keep the two batches in separate lanes. Inspect grants directly
 * so a turn or a stationary neighbour cannot pass for waiting on a path. */
#include "test.h"
#include "t_move_overtake_yield.h"

bool msr_setup(int n, float collision, edict_t **units);

static void path_cohorts(bool shared) {
    edict_t *u[100];
    if (!msr_setup(100, 0, u)) return;
    level.time = 1100;
    FOR_LOOP(i, 100) {
        u[i]->s.origin2 = MAKE(vec2_t, -1200, -3184.0f + 64 * i);
        gi.LinkEntity(u[i]);
    }
    FOR_LOOP(i, 100) {
        if (i == 80) oy_frame();
        vec2_t const goal = { 0, shared ? 0 : u[i]->s.origin2.y + 768 };
        T_ASSERT(unit_issueorder(u[i], "move", &goal));
    }
    oy_frame();
    /* Two services, then one. Finish the first 80 and serve the newest
     * seven of the later twenty from the remaining budget. */
    FOR_LOOP(i, 100) {
        bool const pending = u[i]->movement->path_request != 0;
        T_EQ(pending, i >= 80 && i < 93);
    }
    reset_entities();
    setup_test_world();
}

TEST(wc3_path_cohorts, earlier_orders_keep_their_place) {
    path_cohorts(true);
    path_cohorts(false);
}
#endif
