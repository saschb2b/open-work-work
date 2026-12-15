#ifdef BZ_TESTS
/*
 * t_path_budget.c — 1.29.2 hands out paths from one budget, newest request first (#1228,
 * tools/parity/probes/path-queue.j, docs/games/warcraft-3/unit-placement-cells.md "Path requests").
 *
 * Measured on a flat map, Shades 128 apart ordered 1200 north in one loop: 25 all took their first step at 0.04 s;
 * 100 went in batches of 29, 29, 29 and 13 at 0.04, 0.10, 0.16 and 0.22 s, the last ordered first. Covered through unit_issueorder "move" and the real G_RunFrame scheduler.
 */

#include <string.h>
#include "t_utils.h"
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

#define PB_CELLS 192 // pathmap cells per side; 6144 world units, room for five rows of 20 and their walk
#define PB_MAX 100 // walkers in the largest scene
#define PB_TICKS 6 // ticks of 100 ms; past 1.29.2's last first step at 0.22 s

static uint8_t pb_cells[PB_CELLS * PB_CELLS];

static void pb_frame(void) {
    level.started = level.scriptsStarted = true;
    level.time += FRAMETIME;
    globals.RunFrame();
}

static void pb_world(void) {
    reset_entities();
    setup_test_world();
    memset(pb_cells, 0, sizeof(pb_cells));
    CM_SetupTestPathmap(PB_CELLS, PB_CELLS, pb_cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-PB_CELLS * 16.0f, -PB_CELLS * 16.0f},
                                          .max = {PB_CELLS * 16.0f, PB_CELLS * 16.0f}));
    gi.ClearWorld();
    level.time = 1000;
}

/* n Footmen 128 apart, 20 to a row from (-1280, -1500), in ents in creation order; false if any is missing. */
static bool pb_make(uint32_t n, edict_t **ents) {
    char src[512];
    snprintf(src, sizeof(src), "function main takes nothing returns nothing\n  local integer i = 0\n  loop\n"
             "    exitwhen i >= %u\n    call CreateUnit(Player(0), 'hfoo', -1280.0 + (i - i / 20 * 20) * 128.0, "
             "-1500.0 + (i / 20) * 128.0, 90.0)\n    set i = i + 1\n  endloop\nendfunction\n", n);
    T_ASSERT(run_test_jass(src));
    uint32_t got = 0;
    FOR_LOOP(e, globals.num_edicts)
        if (g_edicts[e].inuse && g_edicts[e].class_id == MAKEFOURCC('h', 'f', 'o', 'o') && got < n)
            ents[got++] = &g_edicts[e];
    T_EQ(got, n);
    return got == n;
}

/* Orders n walkers 1200 north in creation order, as path-queue.j's loop, and writes the tick each first moved
 * (PB_TICKS when it never did). */
static void pb_first_steps(uint32_t n, int *first, bool shifted) {
    edict_t *ents[PB_MAX];
    vec2_t start[PB_MAX];
    FOR_LOOP(i, n) first[i] = -1;
    pb_world();
    if (!pb_make(n, ents)) return;
    FOR_LOOP(i, n) {
        /* Translating the grid changes the first waypoint on long walks.
         * Keep both the original fixture and the actual path-queue.j rows. */
        if (!shifted) {
            ents[i]->s.origin2 = MAKE(vec2_t, -2560.0f + i % 20 * 128, -3000.0f + i / 20 * 128);
            gi.LinkEntity(ents[i]);
        }
        start[i] = ents[i]->s.origin2, first[i] = PB_TICKS;
        T_ASSERT(unit_issueorder(ents[i], "move", &MAKE(vec2_t, start[i].x, start[i].y + 1200.0f)));
    }
    FOR_LOOP(tick, PB_TICKS) {
        pb_frame();
        FOR_LOOP(i, n)
            if (first[i] == PB_TICKS && Vector2_distance(&ents[i]->s.origin2, &start[i]) > 0.5f) first[i] = tick;
    }
}

TEST(wc3_path_budget, twenty_walkers_all_start_at_once) {
    int first[PB_MAX];
    pb_first_steps(20, first, true);
    FOR_LOOP(i, 20) T_EQ(first[i], 0);
}

TEST(wc3_path_budget, a_hundred_start_in_batches_the_last_ordered_first) {
    int first[PB_MAX], counts[PB_TICKS + 1] = { 0 };
    pb_first_steps(PB_MAX, first, false);
    FOR_LOOP(i, PB_MAX) if (first[i] >= 0) counts[first[i]]++;
    fprintf(stderr, "wc3_path_budget: first steps by tick %d %d %d %d, never %d\n", counts[0], counts[1], counts[2],
            counts[3], counts[PB_TICKS]);
    /* Two services of 29 in the first tick, the rest in the next: 1.29.2's last went at 0.22 s. */
    T_EQ(counts[0], 58);
    T_EQ(counts[1], 42);
    /* Newest first: no walker started before one ordered after it. */
    FOR_LOOP(i, PB_MAX - 1) T_ASSERT(first[i] >= first[i + 1]);
    /* At (-1280,-1500) 1.29.2 instead released 37, 31, 29 and 3. */
    pb_first_steps(PB_MAX, first, true);
    FOR_LOOP(i, PB_MAX) T_EQ(first[i], i < 32);
}

/* A request still waiting at a save is runtime state (movement_t.path_request, save version 219): loading clears
 * it, so after the load the whole crowd walks in the first tick. */
TEST(wc3_path_budget, a_load_serves_the_requests_pending_at_the_save) {
    cstring_t const filename = Test_TempPath("wc3-save-path-budget.bin");
    edict_t *ents[PB_MAX];
    vec2_t start[PB_MAX];
    uint32_t pending = 0, moved = 0;
    pb_world();
    if (!pb_make(PB_MAX, ents)) return;
    FOR_LOOP(i, PB_MAX) {
        start[i] = ents[i]->s.origin2;
        T_ASSERT(unit_issueorder(ents[i], "move", &MAKE(vec2_t, start[i].x, start[i].y + 1200.0f)));
        pending += ents[i]->movement && ents[i]->movement->path_request;
    }
    T_EQ(pending, PB_MAX);
    T_ASSERT(WriteGame(filename));
    T_ASSERT(ReadGame(filename));
    pending = 0;
    FOR_LOOP(i, PB_MAX) pending += ents[i]->movement && ents[i]->movement->path_request;
    T_EQ(pending, 0);
    pb_frame();
    FOR_LOOP(i, PB_MAX) moved += Vector2_distance(&ents[i]->s.origin2, &start[i]) > 0.5f;
    T_EQ(moved, PB_MAX);
    remove(filename);
}
#endif
