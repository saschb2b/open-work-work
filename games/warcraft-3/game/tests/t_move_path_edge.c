#ifdef BZ_TESTS
/* #1228. The north end of path-cohorts.j runs out of walkable map.
 * The top 12 ordered to y 3072 moved in fours, 120 ms apart. At
 * y 3056 all 12 moved together. Both orders resolve to the same row. */
#include "test.h"
#include "t_move_overtake_yield.h"

bool msr_setup(int n, float collision, edict_t **units);

static bool mpe_world(int n, edict_t **u) {
    static uint8_t cells[256 * 256];
    if (!msr_setup(n, 0, u)) return false;
    level.time = 900;
    memset(cells + 224 * 256, CM_PATHING_UNWALKABLE, 32 * 256);
    CM_SetupTestPathmap(256, 256, cells);
    return true;
}

static void mpe_edge(float y) {
    edict_t *u[12];
    if (!mpe_world(12, u)) return;
    FOR_LOOP(i, 12) {
        u[i]->s.origin2 = MAKE(vec2_t, -1200, 2320.0f + 64 * i);
        u[i]->facing = 0;
        gi.LinkEntity(u[i]);
        T_ASSERT(unit_issueorder(u[i], "move", &MAKE(vec2_t, 0, y)));
        T_FEQ(u[i]->goalentity->s.origin2.y, 3056, 1);
        vec2_t point;
        T_ASSERT(G_GetIssuedOrderPoint(u[i], &point));
        T_FEQ(point.y, y, 1);
    }
    FOR_LOOP(tick, 3) {
        oy_frame();
        int const left = y > 3056 ? 8 - 4 * (int)tick : 0;
        FOR_LOOP(i, 12) {
            T_EQ(!!u[i]->movement->path_request, i < left);
            T_EQ(u[i]->s.origin2.x == -1200, i < left);
        }
    }
    reset_entities();
    setup_test_world();
}

TEST(wc3_move_path_edge, resolving_a_blocked_click_holds_up_the_next_request) {
    mpe_edge(3056);
    mpe_edge(3072);
}

/* The same 20 walkers at the edge take 12 to 16 movement updates
 * on their own. Behind 80 older requests, all 20 leave in two updates. */
static void mpe_row(bool staggered) {
    edict_t *u[100];
    if (!mpe_world(100, u)) return;
    FOR_LOOP(i, 100) {
        u[i]->s.origin2 = MAKE(vec2_t, -1200, -3184.0f + 64 * i);
        if (i == 98) u[i]->s.origin2.y = 3056;
        if (i == 99) u[i]->s.origin2 = MAKE(vec2_t, -1264, 3056);
        u[i]->facing = 0;
        gi.LinkEntity(u[i]);
    }
    int last = 0, first = 0;
    for (int tick = 1; tick <= 13; tick++) {
        if (tick == 1 || (staggered && tick == 2)) {
            int const end = staggered && tick == 1 ? 80 : 100;
            for (int i = tick == 1 ? 0 : 80; i < end; i++) {
                vec2_t const goal = Vector2_add(&u[i]->s.origin2, &MAKE(vec2_t, 1200, 768));
                T_ASSERT(unit_issueorder(u[i], "move", &goal));
            }
        }
        oy_frame();
        int moved = 0;
        FOR_LOOP(i, 100) moved += u[i]->s.origin2.x > (i == 99 ? -1264 : -1200);
        if (!staggered && tick <= 3) T_EQ(moved, tick * 4);
        if (staggered && !first && u[99]->s.origin2.x > -1264) first = tick;
        if (moved == 100) {
            last = tick;
            break;
        }
    }
    if (staggered) {
        T_ASSERT(first >= 7 && first <= 9);
        T_ASSERT(last >= first && last <= first + 1);
    } else {
        T_ASSERT(last >= 11 && last <= 13);
    }
    reset_entities();
    setup_test_world();
}

TEST(wc3_move_path_edge, older_paths_and_blocked_clicks_can_progress_together) {
    mpe_row(false);
    mpe_row(true);
}
#endif
