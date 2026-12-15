#ifdef BZ_TESTS
/* #1228. path-requeue.j. A walker asks for another path after meeting
 * an idle blocker. Its request comes after the service pass, while
 * the other walkers have already stood waiting in that very tick. */
#include "test.h"
#include "t_move_overtake_yield.h"

bool msr_setup(int n, float collision, edict_t **units);

static void mprq_orders(edict_t **u, float east) {
    FOR_LOOP(i, 100) {
        vec2_t const p = u[i]->s.origin2;
        T_ASSERT(unit_issueorder(u[i], "move", &MAKE(vec2_t, p.x + east, p.y + 1200)));
    }
}

static void mprq_wait(bool replace, float east, bool wrap) {
    edict_t *u[102];
    if (!msr_setup(102, 0, u)) return;
    edict_t *walker = u[0], *blocker = u[1];
    walker->collision = blocker->collision = 16;
    walker->s.origin2 = MAKE(vec2_t, 1200, -2400);
    blocker->s.origin2 = MAKE(vec2_t, 1600, -2400);
    FOR_LOOP(i, 100) u[i + 2]->s.origin2 = MAKE(vec2_t, -2560.0f + i % 20 * 128, -3000.0f + i / 20 * 128);
    FOR_LOOP(i, 102) gi.LinkEntity(u[i]);
    T_ASSERT(unit_issueorder(walker, "move", &MAKE(vec2_t, 1200, -400)));
    FOR_LOOP(tick, 8) oy_frame();

    vec2_t const at = walker->s.origin2;
    blocker->s.origin2 = MAKE(vec2_t, at.x, at.y + 45);
    gi.LinkEntity(blocker);
    /* Timer orders precede the walk pass in this frame. Three services
     * leave 13 of the straight requests. Diagonals take several frames. */
    level.time += FRAMETIME;
    mprq_orders(u + 2, east);
    globals.RunFrame();
    T_ASSERT(walker->movement->path_request);
    T_FEQ(Vector2_distance(&at, &walker->s.origin2), 0, 0.1f);
    level.time += FRAMETIME;
    if (wrap) {
        FOR_LOOP(i, MAX_WAYPOINTS) Waypoint_add(&MAKE(vec2_t, 0, 0));
    }
    if (replace) mprq_orders(u + 2, east);
    globals.RunFrame();
    T_NOT_NULL(walker->movement);
    if (!walker->movement) goto done;
    T_FEQ(walker->goalentity->s.origin2.x, 1200, 0.1f);
    T_FEQ(walker->goalentity->s.origin2.y, -400, 0.1f);
    if (!replace) {
        T_ASSERT(u[2]->movement->path_request);
        for (int i = 0; i < 10 && u[2]->movement->path_request; i++) {
            T_ASSERT(walker->movement->path_request);
            T_FEQ(Vector2_distance(&at, &walker->s.origin2), 0, 0.1f);
            oy_frame();
        }
        T_EQ(u[2]->movement->path_request, 0);
        if (walker->movement->path_request) oy_frame();
    }
    T_EQ(walker->movement->path_request, 0);
    T_ASSERT(fabsf(walker->s.origin2.x - at.x) > 1);
done:
    reset_entities();
    setup_test_world();
}

TEST(wc3_move_path_requeue, a_detour_waits_behind_unserved_orders_until_they_are_replaced) {
    mprq_wait(false, 0, false);
    mprq_wait(false, 1200, false);
    mprq_wait(true, 0, false);
}

TEST(wc3_move_path_requeue, a_waiting_move_keeps_its_issued_point_when_other_orders_fill_the_ring) {
    mprq_wait(true, 0, true);
}
#endif
