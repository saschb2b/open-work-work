#ifdef BZ_TESTS
/* #1608. Follow the edge walkers after their turn using the same ten-unit
 * placements as t_move_spawn_release.c. Each pair of radii shares a square. */
#include "test.h"
#include "t_move_overtake_yield.h"

bool msr_setup(int n, float collision, edict_t **units);

static void pile_trail(int radius) {
    edict_t *u[10];
    vec2_t start[10];
    if (!msr_setup(10, radius, u)) return;
    FOR_LOOP(i, 10) {
        start[i] = u[i]->s.origin2;
        T_ASSERT(unit_issueorder(u[i], "move", &MAKE(vec2_t, i * 128, 0)));
    }
    oy_frame();
    oy_frame();
    /* The north-west walker waits above its starting cell behind walker 5.
     * On the wider grid three walkers have turned from north to south. */
    int const rear = radius < 16 ? 6 : 9;
    if (radius < 16) {
        T_FEQ(u[6]->s.origin2.y, start[6].y + 18, 1);
        T_ASSERT(u[5]->s.origin2.x > start[5].x);
    } else {
        T_FEQ(u[1]->s.origin2.y, start[1].y - 18, 1);
        T_FEQ(u[2]->s.origin2.y, start[2].y - 18, 1);
        T_FEQ(u[9]->s.origin2.y, start[9].y - 18, 1);
        oy_frame();
        T_ASSERT(u[2]->s.origin2.x > start[2].x);
        T_FEQ(u[9]->s.origin2.y, start[9].y - 18, 1);
    }
    T_FEQ(u[rear]->s.origin2.x, start[rear].x, 1);
    FOR_LOOP(tick, 10) oy_frame();
    T_ASSERT(u[rear]->s.origin2.x > start[rear].x);
    reset_entities();
    setup_test_world();
}

TEST(wc3_move_pile_trail, one_cell_waits_after_the_north_hop) {
    pile_trail(0);
    pile_trail(8);
}

TEST(wc3_move_pile_trail, two_cells_turn_south_then_wait) {
    pile_trail(16);
    pile_trail(24);
}
#endif
