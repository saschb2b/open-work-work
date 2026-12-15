#ifdef BZ_TESTS
/* #1228. Compare first movement and actual grants on the same flat map.
 * The walkers face within PropWindow, with no neighbour on the first step. */
#include "test.h"
#include "t_move_overtake_yield.h"

bool msr_setup(int n, float collision, edict_t **units);

/* path-cost.j. Vary only the offset of each destination from its walker. */
static void mpc_grid(vec2_t offset, int lo, int hi) {
    edict_t *u[100];
    vec2_t start[100];
    if (!msr_setup(100, 0, u)) return;
    FOR_LOOP(i, 100) {
        start[i] = MAKE(vec2_t, -2560.0f + i % 20 * 128, -3000.0f + i / 20 * 128);
        u[i]->s.origin2 = start[i];
        gi.LinkEntity(u[i]);
        vec2_t const goal = Vector2_add(&start[i], &offset);
        T_ASSERT(unit_issueorder(u[i], "move", &goal));
    }
    int last = 0, left = 100;
    while (left && last < 20) {
        oy_frame();
        last++;
        int next = 0;
        FOR_LOOP(i, 100) {
            bool const held = u[i]->movement->path_request != 0;
            T_EQ(held, Vector2_distance(&u[i]->s.origin2, &start[i]) < 0.5f);
            T_ASSERT(!held || next == i);
            next += held;
        }
        left = next;
    }
    T_EQ(left, 0);
    T_ASSERT(last >= lo && last <= hi);
    reset_entities();
    setup_test_world();
}

TEST(wc3_move_path_cost, open_routes_share_the_search_budget) {
    mpc_grid(MAKE(vec2_t, 0, 1200), 2, 3);
    mpc_grid(MAKE(vec2_t, 1200, 1200), 6, 7);
    mpc_grid(MAKE(vec2_t, 600, 1200), 14, 16);
}

/* At different frame boundaries the same six services combine differently.
 * The expected cuts are the cumulative 37,35,39,33,41,15 of path-queue.j. */
static void mpc_long(uint32_t time, int const *granted) {
    edict_t *u[200];
    if (!msr_setup(200, 0, u)) return;
    level.time = time;
    FOR_LOOP(i, 200) {
        u[i]->s.origin2 = MAKE(vec2_t, -2560.0f + i % 20 * 128, -3000.0f + i / 20 * 128);
        gi.LinkEntity(u[i]);
        vec2_t const goal = Vector2_add(&u[i]->s.origin2, &MAKE(vec2_t, 0, 3400));
        T_ASSERT(unit_issueorder(u[i], "move", &goal));
    }
    FOR_LOOP(tick, 4) {
        oy_frame();
        FOR_LOOP(i, 200) T_EQ(!!u[i]->movement->path_request, i < 200 - granted[tick]);
    }
    reset_entities();
    setup_test_world();
}

TEST(wc3_move_path_cost, straight_search_stops_at_the_next_long_route_waypoint) {
    mpc_long(900, (int const[]){37, 111, 185, 200});
    mpc_long(1000, (int const[]){72, 144, 185, 200});
}

/* path-cohorts.j scenes 6/7. The first 80 finish by 0.7 s. On separate
 * goals the later 20 start at 0.8 s, on one shared goal at 0.7 to 0.9 s. */
static void mpc_staggered(bool shared) {
    edict_t *u[100];
    if (!msr_setup(100, 0, u)) return;
    level.time = 1100;
    FOR_LOOP(i, 100) {
        u[i]->s.origin2 = MAKE(vec2_t, -1200, -3184.0f + 64 * i);
        u[i]->facing = 0;
        gi.LinkEntity(u[i]);
    }
    int early = 0, first = 0, last = 0;
    bool moved[100] = { false };
    for (int tick = 1; tick <= 12; tick++) {
        if (tick <= 2) {
            for (int i = tick == 1 ? 0 : 80; i < (tick == 1 ? 80 : 100); i++) {
                vec2_t const goal = { 0, shared ? 0 : u[i]->s.origin2.y + 768 };
                T_ASSERT(unit_issueorder(u[i], "move", &goal));
            }
        }
        oy_frame();
        /* Starting 80 on this row in isolation gave six or seven per
         * service. Here two services precede the next order. */
        if (tick == 1 && !shared) {
            int released = 0;
            FOR_LOOP(i, 80) released += !u[i]->movement->path_request;
            T_ASSERT(released >= 12 && released <= 14);
        }
        FOR_LOOP(i, 100) {
            if (moved[i] || u[i]->s.origin2.x <= -1199) continue;
            moved[i] = true;
            if (i < 80) early = tick;
            else {
                if (!first) first = tick;
                last = tick;
            }
        }
    }
    FOR_LOOP(i, 100) T_ASSERT(moved[i]);
    T_ASSERT(early >= 6 && early <= 8);
    T_ASSERT(first >= 7 && first <= 9);
    T_ASSERT(last >= 8 && last <= 10);
    reset_entities();
    setup_test_world();
}

TEST(wc3_move_path_cost, the_later_wave_waits_for_the_earlier_routes) {
    mpc_staggered(false);
    mpc_staggered(true);
}
#endif
