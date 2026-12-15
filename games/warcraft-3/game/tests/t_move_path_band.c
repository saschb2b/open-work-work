#ifdef BZ_TESTS
/* #1228. path-cost.j with a 2560 by 64 unwalkable strip. The first
 * turn round the strip, not the clear distance beyond, dominates work. */
#include "test.h"
#include "t_move_overtake_yield.h"

bool msr_setup(int n, float collision, edict_t **units);

static void mpb_wave(float distance) {
    edict_t *u[100];
    vec2_t start[100];
    if (!msr_setup(100, 0, u)) return;
    FOR_LOOP(y, 2) FOR_LOOP(x, 80) {
        vec2_t const p = { -2624.0f + x * 32, -2000.0f + y * 32 };
        T_ASSERT(CM_SetTerrainPathingFlags(&p, CM_PATHING_UNWALKABLE, true) >= 0);
    }
    CM_BakeStaticObstacles();
    FOR_LOOP(i, 100) {
        start[i] = MAKE(vec2_t, -2560.0f + i % 20 * 128, -3000.0f + i / 20 * 128);
        u[i]->s.origin2 = start[i];
        gi.LinkEntity(u[i]);
        vec2_t const goal = {start[i].x, start[i].y + distance};
        T_ASSERT(!CM_LineIsWalkable(&start[i], &goal));
        T_ASSERT(unit_issueorder(u[i], "move", &goal));
    }
    int last = 0, grants = 0;
    while (last < 16) {
        oy_frame();
        last++;
        int waiting = 0, standing = 0;
        FOR_LOOP(i, 100) {
            waiting += !!u[i]->movement->path_request;
            standing += Vector2_distance(&u[i]->s.origin2, &start[i]) < 0.5f;
        }
        if (!waiting && !grants) grants = last;
        if (!standing) break;
    }
    /* All 100 had moved after 13 services (0.76 s) in both runs. */
    T_ASSERT(grants >= 7 && grants <= 9);
    T_ASSERT(last >= 7 && last <= 10);
    reset_entities();
    setup_test_world();
}

TEST(wc3_move_path_band, clear_distance_after_the_turn_does_not_change_release) {
    mpb_wave(1200);
    mpb_wave(2400);
}
#endif
