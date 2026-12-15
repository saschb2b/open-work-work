#ifdef BZ_TESTS
/* #1228. Keep the two batches in separate lanes. Inspect grants directly
 * so a turn or a stationary neighbour cannot pass for waiting on a path. */
#include "test.h"
#include "t_move_overtake_yield.h"

bool msr_setup(int n, float collision, edict_t **units);

static void path_cohorts(bool shared, int offset) {
    edict_t *u[100];
    if (!msr_setup(100, 0, u)) return;
    level.time = 1100;
    FOR_LOOP(i, 100) {
        u[i]->s.origin2 = MAKE(vec2_t, !shared && !offset ? -1232 : -1200, -3184.0f + 64 * i);
        gi.LinkEntity(u[i]);
    }
    FOR_LOOP(i, 100) {
        if (i == 80) oy_frame();
        vec2_t const goal = { u[i]->s.origin2.x + 1200, shared ? 0 : u[i]->s.origin2.y + offset };
        T_ASSERT(unit_issueorder(u[i], "move", &goal));
    }
    /* Check every grant boundary. Only straight lanes still fit 87 in
     * three services. On longer searches check order until both waves drain. */
    int total = 0;
    for (int tick = 2; total < 100 && tick <= 10; tick++) {
        oy_frame();
        int now = 0;
        FOR_LOOP(i, 100) now += !u[i]->movement->path_request;
        T_ASSERT(now > total);
        if (tick == 2 && !shared && !offset) T_EQ(now, 87);
        FOR_LOOP(i, 100) {
            int const rank = i < 80 ? 79 - i : 80 + 99 - i;
            T_EQ(!!u[i]->movement->path_request, rank >= now);
        }
        total = now;
    }
    T_EQ(total, 100);
    reset_entities();
    setup_test_world();
}

TEST(wc3_path_cohorts, earlier_orders_keep_their_place) {
    path_cohorts(false, 0);
    path_cohorts(true, 0);
    path_cohorts(false, 768);
}
#endif
