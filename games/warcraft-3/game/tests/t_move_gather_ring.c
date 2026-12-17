#ifdef BZ_TESTS
/* #969. 35 Shades made at one point, all ordered to the origin at 350.
 * In the centred probe all stay within three rows along the approach.
 * One walker on each run takes an adjacent cell across it (west run
 * y 144, south run x -112). The tail used to stand five rows back. */
#include "test.h"
#include "t_move_overtake_yield.h"

bool msr_setup(int n, float collision, edict_t **units);

/* Just before the north row, walker 13 went up the outside of an occupied west
 * edge. At 18.0 seconds it was still west of the resting unit at (-90,17). */
TEST(wc3_move_gather_ring, a_blocked_edge_sends_the_walker_around_the_crowd) {
    edict_t *u[27];
    if (!msr_setup(27, 0, u)) return;
    FOR_LOOP(i, 25) u[i]->s.origin2 = MAKE(vec2_t, -48.0f + i % 5 * 32, -48.0f + i / 5 * 32);
    u[25]->s.origin2 = MAKE(vec2_t, -90.1f, 16.7f);
    u[26]->s.origin2 = MAKE(vec2_t, -119.7f, 41.8f);
    FOR_LOOP(i, 27) gi.LinkEntity(u[i]);
    u[26]->unitinfo.MoveSpeed = 350;
    u[26]->facing = DEG2RAD(342);
    T_ASSERT(unit_issueorder(u[26], "move", &MAKE(vec2_t, 0, 0)));
    oy_frame();
    T_ASSERT(u[26]->s.origin2.x < -90.1f);
    T_ASSERT(u[26]->s.origin2.y > 60);
    T_NOT_NULL(u[26]->movement);
    reset_entities();
    setup_test_world();
}

/* In the centred probe at 18.4 s, the inner five rows were full. Walker 13 advanced
 * east along the north edge to (-27.4,111.7) before it shared a cell with 8. */
TEST(wc3_move_gather_ring, a_walker_on_the_north_edge_follows_that_row) {
    edict_t *u[28];
    if (!msr_setup(28, 0, u)) return;
    FOR_LOOP(i, 25) u[i]->s.origin2 = MAKE(vec2_t, -48.0f + i % 5 * 32, -48.0f + i / 5 * 32);
    u[25]->s.origin2 = MAKE(vec2_t, -90.1f, 16.7f);
    u[26]->s.origin2 = MAKE(vec2_t, -62.3f, 109.6f);
    u[27]->s.origin2 = MAKE(vec2_t, 26.9f, 111.1f);
    FOR_LOOP(i, 28) gi.LinkEntity(u[i]);
    u[26]->unitinfo.MoveSpeed = 350;
    u[26]->facing = DEG2RAD(6.5f);
    T_ASSERT(unit_issueorder(u[26], "move", &MAKE(vec2_t, 0, 0)));
    oy_frame();
    T_FEQ(u[26]->s.origin2.x, -27.4f, 5);
    T_FEQ(u[26]->s.origin2.y, 111.7f, 5);
    T_NOT_NULL(u[26]->movement);
    u[27]->s.origin2 = MAKE(vec2_t, 33.9f, 111.2f);
    gi.LinkEntity(u[27]);
    oy_frame();
    T_FEQ(u[26]->s.origin2.x, 7.6f, 5);
    T_FEQ(u[26]->s.origin2.y, 112.0f, 5);
    reset_entities();
    setup_test_world();
}

/* At 18.6 s walkers 8 and 13 are both in (0,3). With the squares below,
 * below-right and right held, 13 stops at the centre of (1,4). */
TEST(wc3_move_gather_ring, a_shared_arrival_cell_releases_to_a_neighbour) {
    edict_t *u[28];
    if (!msr_setup(28, 0, u)) return;
    FOR_LOOP(i, 25) u[i]->s.origin2 = MAKE(vec2_t, -48.0f + i % 5 * 32, -48.0f + i / 5 * 32);
    u[25]->s.origin2 = MAKE(vec2_t, 54, 110);
    u[26]->s.origin2 = MAKE(vec2_t, 23.5f, 109.5f);
    u[27]->s.origin2 = MAKE(vec2_t, 7.6f, 112);
    FOR_LOOP(i, 28) gi.LinkEntity(u[i]);
    u[27]->unitinfo.MoveSpeed = 350;
    u[27]->facing = DEG2RAD(270);
    T_ASSERT(unit_issueorder(u[27], "move", &MAKE(vec2_t, 0, 0)));
    oy_frame();
    T_FEQ(u[27]->s.origin2.x, 48, 0.1f);
    T_FEQ(u[27]->s.origin2.y, 144, 0.1f);
    T_NULL(u[27]->movement);
    reset_entities();
    setup_test_world();
}

static void mgr_wave(vec2_t start, float facing) {
    edict_t *u[35];
    if (!zcc_wave(u, start, MAKE(vec2_t, 0, 0), true)) return;
    FOR_LOOP(i, 35) u[i]->facing = facing;
    FOR_LOOP(tick, 250) oy_frame();
    FOR_LOOP(i, 35) {
        vec2_t const p = u[i]->s.origin2;
        T_NULL(u[i]->movement);
        float const along = start.x ? p.x : p.y, across = start.x ? p.y : p.x;
        T_ASSERT(fabsf(floorf(along / 32)) <= 3);
        T_ASSERT(fabsf(floorf(across / 32)) <= 4);
        FOR_LOOP(j, i) {
            vec2_t const q = u[j]->s.origin2;
            T_ASSERT(floorf(p.x / 32) != floorf(q.x / 32) || floorf(p.y / 32) != floorf(q.y / 32));
        }
    }
    reset_entities();
    setup_test_world();
}

TEST(wc3_move_gather_ring, the_last_row_fills_the_sides_of_the_click) {
    mgr_wave(MAKE(vec2_t, -2560, 0), 0);
    mgr_wave(MAKE(vec2_t, 0, -2560), DEG2RAD(90));
}
#endif
