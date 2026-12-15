#ifdef BZ_TESTS
/* #1608. RemoveUnit retires the handle after the frame. In a row of
 * probes a walker from the previous scene still asked the new front
 * rank to stand aside on the frame the two waves changed places. */
#include "test.h"
#include "t_move_overtake_yield.h"

bool msr_setup(int n, float collision, edict_t **units);

TEST(wc3_move_replaced_wave, the_retiring_walker_cannot_hold_the_next_wave) {
    edict_t *u[2];
    if (!msr_setup(2, 0, u)) return;
    u[0]->s.origin2 = MAKE(vec2_t, -2560 + 113.6f, -6);
    u[1]->s.origin2 = MAKE(vec2_t, -2560 + 144, -16);
    u[1]->collision = 16;
    FOR_LOOP(i, 2) {
        u[i]->facing = 0;
        gi.LinkEntity(u[i]);
    }
    T_ASSERT(unit_issueorder(u[0], "move", &MAKE(vec2_t, 0, 0)));
    G_DeferScriptUnitRemoval(u[0]);
    T_ASSERT(unit_issueorder(u[1], "move", &MAKE(vec2_t, 1664, 0)));
    oy_frame();
    T_ASSERT(u[1]->s.origin2.x > -2560 + 144);
    T_EQ(u[1]->movement->yield_until, 0);
    reset_entities();
    setup_test_world();
}

TEST(wc3_move_replaced_wave, removed_requests_leave_the_service_free) {
    edict_t *u[30];
    if (!msr_setup(30, 0, u)) return;
    level.time = 900;
    FOR_LOOP(i, 30) {
        float const x = -2048.0f + i * 128;
        u[i]->s.origin2 = MAKE(vec2_t, x, -3000);
        gi.LinkEntity(u[i]);
        T_ASSERT(unit_issueorder(u[i], "move", &MAKE(vec2_t, x, -1800)));
        if (i) G_DeferScriptUnitRemoval(u[i]);
    }
    oy_frame();
    T_ASSERT(u[0]->s.origin2.y > -3000);
    T_EQ(u[0]->movement->path_request, 0);
    reset_entities();
    setup_test_world();
}
#endif
