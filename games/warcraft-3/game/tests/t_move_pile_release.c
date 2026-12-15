#ifdef BZ_TESTS
/* #1608. path-cohorts.j scenes 0 and 1 differ only in the destinations.
 * Both release the same edge walkers and stop the northern one after turning. */
#include "test.h"
#include "t_move_overtake_yield.h"

bool msr_setup(int n, float collision, edict_t **units);

static void mpr_trail(bool shared) {
    edict_t *u[10];
    vec2_t start[10];
    if (!msr_setup(10, 0, u)) return;
    FOR_LOOP(i, 10) {
        start[i] = u[i]->s.origin2;
        T_ASSERT(unit_issueorder(u[i], "move", &MAKE(vec2_t, shared ? 0 : i * 128, 0)));
    }
    float stop = 0;
    for (int tick = 1; tick <= 12; tick++) {
        oy_frame();
        vec2_t const offset = Vector2_sub(&u[5]->s.origin2, &start[5]);
        if (tick == 1) {
            T_FEQ(offset.x, 0, 1);
            T_FEQ(offset.y, 18, 6);
            T_ASSERT(u[7]->s.origin2.x < start[7].x);
            T_ASSERT(u[7]->s.origin2.y > start[7].y + 0.5f);
        }
        if (tick == 2) T_FEQ(u[6]->s.origin2.x, start[6].x, 1);
        /* Walker 7 turns up the back of the pile before going east. */
        if (tick == 4) {
            T_ASSERT(u[7]->s.origin2.x < start[7].x);
            T_ASSERT(u[7]->s.origin2.y >= start[7].y + 32);
        }
        if (tick == 5) stop = offset.x;
        if (tick >= 5 && tick <= 8) {
            T_FEQ(offset.x, 54, 6);
            T_FEQ(offset.x, stop, 1);
            T_FEQ(offset.y, 19, 6);
        }
        if (tick == 12) T_ASSERT(offset.x > stop + 6);
    }
    reset_entities();
    setup_test_world();
}

TEST(wc3_move_pile_release, shared_point_keeps_the_side_hop_and_pause) { mpr_trail(true); }
TEST(wc3_move_pile_release, separate_points_keep_the_side_hop_and_pause) { mpr_trail(false); }

/* Removing just the follower before the orders leaves the edge open.
 * The leader still steps north, but no one asks it to stand aside. */
TEST(wc3_move_pile_release, no_pause_without_the_follower) {
    edict_t *u[10];
    if (!msr_setup(10, 0, u)) return;
    vec2_t const start = u[5]->s.origin2;
    G_FreeEdict(u[6]);
    FOR_LOOP(i, 10)
        if (i != 6) T_ASSERT(unit_issueorder(u[i], "move", &MAKE(vec2_t, i * 128, 0)));
    oy_frame();
    T_FEQ(u[5]->s.origin2.y, start.y + 18, 6);
    FOR_LOOP(tick, 7) oy_frame();
    T_ASSERT(u[5]->s.origin2.x > start.x + 100);
    reset_entities();
    setup_test_world();
}

/* The next row can still be occupied when the wait ends. Walkers 19 and
 * 20 reach y 130 on a second hop. Walker 25 steps south to y -120. */
TEST(wc3_move_pile_release, held_row_steps_out_again) {
    edict_t *u[35];
    if (!zcc_wave(u, MAKE(vec2_t, -2560, 0), MAKE(vec2_t, 0, 0), true)) return;
    FOR_LOOP(tick, 5) {
        oy_frame();
        if (!tick) {
            /* Turning through PropWindow leaves a small forward
             * component on the first update (3,9 then 2,20). */
            T_FEQ(u[19]->s.origin2.x, -2560 - 16 + 2, 1);
            T_FEQ(u[19]->s.origin2.y, 100, 1);
        }
    }
    T_FEQ(u[19]->s.origin2.y, 130, 11);
    T_FEQ(u[20]->s.origin2.y, 130, 11);
    T_FEQ(u[25]->s.origin2.y, -120, 16);
    reset_entities();
    setup_test_world();
}

TEST(wc3_move_pile_release, overlapping_footprints_wait_then_turn_out_again) {
    edict_t *u[10];
    if (!msr_setup(10, 16, u)) return;
    vec2_t start[10];
    FOR_LOOP(i, 10) {
        start[i] = u[i]->s.origin2;
        T_ASSERT(unit_issueorder(u[i], "move", &MAKE(vec2_t, i * 128, 0)));
    }
    FOR_LOOP(tick, 8) {
        oy_frame();
        if (tick >= 1 && tick < 6) T_FEQ(u[4]->s.origin2.x, start[4].x + 12, 8);
    }
    T_ASSERT(u[4]->s.origin2.x > start[4].x + 20);
    T_ASSERT(u[6]->s.origin2.y >= start[6].y + 64);
    reset_entities();
    setup_test_world();
}
#endif
