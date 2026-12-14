#ifdef BZ_TESTS
/*
 * t_route_fields.c — a crowd ordered past an obstacle to points of its own starts within 1.29.2's path budget, not
 * after one flow field per point (#1455, tools/parity/probes/path-cost.j, docs/games/warcraft-3/pathfinding.md).
 *
 * path-cost.j: 100 Shades, 128 apart and 20 to a row, ordered 1200 north of themselves in one loop, with an
 * unwalkable band 64 deep and 2560 wide across their way 500 ahead of the front row. In 1.29.2 the last took its
 * first step at 0.76 s, in batches every 0.06 s. Here a route round the band outgrew the bounded A*, so each walker
 * waited for a flow field of its own, built one at a time: the last moved at 5.0 s. Covered through
 * unit_issueorder "move" and the real G_RunFrame scheduler.
 */

#include <string.h>
#include "t_utils.h"

#define RFD_CELLS 192 // pathmap cells per side; 6144 world units, room for five rows of 20, the band and their walk
#define RFD_N 100 // walkers, as path-cost.j
#define RFD_TICKS 10 // ticks of 100 ms; past 1.29.2's last first step at 0.76 s
#define RFD_BAND_Y -500.0f // world y of the band's lower edge; 500 ahead of the front row at -1000

static uint8_t rfd_cells[RFD_CELLS * RFD_CELLS];

static void rfd_frame(void) {
    level.started = level.scriptsStarted = true;
    level.time += FRAMETIME;
    globals.RunFrame();
}

/* The flat world with a band `width` wide centred on the formation (x -64), two cells deep. */
static void rfd_world(float width) {
    int const cy = (int)((RFD_BAND_Y + RFD_CELLS * 16.0f) / 32.0f);
    reset_entities();
    setup_test_world();
    memset(rfd_cells, 0, sizeof(rfd_cells));
    for (float x = -64.0f - width * 0.5f; x < -64.0f + width * 0.5f; x += 32.0f)
        FOR_LOOP(row, 2) rfd_cells[(cy + row) * RFD_CELLS + (int)((x + RFD_CELLS * 16.0f) / 32.0f)] = CM_PATHING_UNWALKABLE;
    CM_SetupTestPathmap(RFD_CELLS, RFD_CELLS, rfd_cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-RFD_CELLS * 16.0f, -RFD_CELLS * 16.0f},
                                          .max = {RFD_CELLS * 16.0f, RFD_CELLS * 16.0f}));
    gi.ClearWorld();
    level.time = 1000;
}

/* RFD_N Footmen 128 apart, 20 to a row from (-1280, -1512), ordered 1200 north in creation order; writes the tick
 * each first moved (RFD_TICKS when it never did) and returns the last tick any first moved. */
static int rfd_first_steps(float width, int *first) {
    edict_t *ents[RFD_N];
    vec2_t start[RFD_N];
    uint32_t got = 0;
    int last = -1;
    rfd_world(width);
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n  local integer i = 0\n  loop\n"
             "    exitwhen i >= 100\n    call CreateUnit(Player(0), 'hfoo', -1280.0 + (i - i / 20 * 20) * 128.0, "
             "-1512.0 + (i / 20) * 128.0, 90.0)\n    set i = i + 1\n  endloop\nendfunction\n"));
    FOR_LOOP(e, globals.num_edicts)
        if (g_edicts[e].inuse && g_edicts[e].class_id == MAKEFOURCC('h', 'f', 'o', 'o') && got < RFD_N)
            ents[got++] = &g_edicts[e];
    T_EQ(got, RFD_N);
    if (got != RFD_N) return -1;
    FOR_LOOP(i, RFD_N) {
        start[i] = ents[i]->s.origin2, first[i] = RFD_TICKS;
        T_ASSERT(unit_issueorder(ents[i], "move", &MAKE(vec2_t, start[i].x, start[i].y + 1200.0f)));
    }
    FOR_LOOP(tick, RFD_TICKS) {
        rfd_frame();
        FOR_LOOP(i, RFD_N)
            if (first[i] == RFD_TICKS && Vector2_distance(&ents[i]->s.origin2, &start[i]) > 0.5f) first[i] = tick, last = tick;
    }
    return last;
}

/* 1.29.2's 0.04 and 0.10 s services fall in the first tick, 0.16 and 0.22 s in the second, ..., 0.76 s in the
 * seventh (tick 6). Every walker is off by then. */
TEST(wc3_route_fields, a_crowd_past_a_band_to_points_of_its_own_is_off_by_0_76_s) {
    int first[RFD_N], late = 0;
    int const last = rfd_first_steps(2560.0f, first);
    FOR_LOOP(i, RFD_N) late += first[i] > 6;
    T_EQ(late, 0);
    T_ASSERT(last >= 0 && last <= 6);
}
#endif
