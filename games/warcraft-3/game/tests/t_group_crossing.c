#ifdef BZ_TESTS
/*
 * t_group_crossing.c — two groups crossing head-on pass each other without long detours, as in 1.29.2 (issue #686).
 *
 * Measured in 1.29.2 on (4)LostTemple's open ground (route probe s5, docs/games/warcraft-3/route-traces.md): two
 * blocks of eight Footmen, 2 across and 4 along y, 2400 apart, each given one GroupPointOrder "move" to the other's
 * start. Up to 300 from their points they walk 2253 units on average and 2418 at most. Open Work Work walked 2715 on
 * average and 3726 at most: two Footmen meeting head-on turned the same way across the map and walked side by side,
 * each in the other's way, for up to 1400 units before coming back.
 *
 * Covered (the JASS native, then the real G_RunFrame scheduler) on an open flat map: every Footman comes within 300 of
 * its group's point, and the mean path up to there is at most 10% longer than 1.29.2's.
 */

#include <math.h>
#include "t_utils.h"
#include <string.h>
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

#define GC_FOOTMAN_RADIUS 31.0f // world units; the Footman's collision in 1.29.2's UnitBalance.slk
#define GC_FOOTMAN_SPEED 270.0f // world units/s; the Footman's speed
#define GC_RETAIL_MEAN 2253.0f // world units; 1.29.2's mean path of the 16 Footmen up to 300 from their point (s5)
#define GC_BOUND 1.10f // fraction; the issue's bound on the mean path against 1.29.2's
#define GC_NEAR 300.0f // world units; the probe's "come within" distance of the group's point
#define GC_RUN_TICKS 300 // ticks of 100 ms; 30 s, three times 1.29.2's slowest arrival (11.4 s)
#define GC_CELLS 128 // pathmap cells per side; 4096 world units, room for the walk
#define GC_UNITS 16 // Footmen; two groups of eight

static uint8_t gc_cells[GC_CELLS * GC_CELLS];

/* An empty 4096-unit world and the two blocks of the probe: group a round (-1200, 0), group b round (1200, 0). */
static uint32_t gc_reset(void) {
    uint32_t count = 0;
    reset_entities();
    setup_test_world();
    memset(gc_cells, 0, sizeof(gc_cells));
    CM_SetupTestPathmap(GC_CELLS, GC_CELLS, gc_cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-GC_CELLS * 16.0f, -GC_CELLS * 16.0f},
                                          .max = {GC_CELLS * 16.0f, GC_CELLS * 16.0f}));
    gi.ClearWorld();
    level.time = 1000;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  group gcA = null\n"
        "  group gcB = null\n"
        "endglobals\n"
        "function gcOrder takes nothing returns nothing\n"
        "  call BJassAssert(GroupPointOrder(gcA, \"move\", 1200.0, 0.0), \"group a ordered\")\n"
        "  call BJassAssert(GroupPointOrder(gcB, \"move\", -1200.0, 0.0), \"group b ordered\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  set gcA = CreateGroup()\n"
        "  set gcB = CreateGroup()\n"
        "  loop\n"
        "    exitwhen i > 7\n"
        "    call GroupAddUnit(gcA, CreateUnit(Player(0), 'hfoo', -1232.0 + (i - i / 2 * 2) * 64.0, 96.0 - (i / 2) * 64.0, 0.0))\n"
        "    call GroupAddUnit(gcB, CreateUnit(Player(0), 'hfoo', 1168.0 + (i - i / 2 * 2) * 64.0, 96.0 - (i / 2) * 64.0, 180.0))\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "endfunction\n"));
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = g_edicts + i;
        if (!ent->inuse || ent->class_id != MAKEFOURCC('h','f','o','o')) continue;
        ent->collision = GC_FOOTMAN_RADIUS, ent->unitinfo.MoveSpeed = GC_FOOTMAN_SPEED;
        count++;
    }
    return count;
}

static void gc_call(cstring_t function) {
    jass_callbyname(level.vm, function, true);
    jass_runevents(level.vm);
    G_RunEvents();
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* The probe's measure: each Footman's path until it first comes within 300 of its group's point. */
TEST(wc3_group_crossing, crossing_groups_pass_without_long_detours) {
    edict_t *units[GC_UNITS];
    vec2_t last[GC_UNITS], goal[GC_UNITS];
    float path[GC_UNITS] = { 0 }, sum = 0, most = 0;
    bool near[GC_UNITS] = { false };
    uint32_t n = 0, arrived = 0;

    T_EQ(gc_reset(), (uint32_t)GC_UNITS);
    gc_call("gcOrder");
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = g_edicts + i;
        if (!ent->inuse || ent->class_id != MAKEFOURCC('h','f','o','o') || n >= GC_UNITS) continue;
        units[n] = ent, last[n] = ent->s.origin2;
        goal[n++] = MAKE(vec2_t, ent->s.origin2.x < 0.0f ? 1200.0f : -1200.0f, 0.0f);
    }
    for (int tick = 0; tick < GC_RUN_TICKS && arrived < n; tick++) {
        level.started = level.scriptsStarted = true;
        level.time += FRAMETIME;
        globals.RunFrame();
        FOR_LOOP(i, n) {
            if (near[i]) continue;
            path[i] += Vector2_distance(&units[i]->s.origin2, &last[i]);
            last[i] = units[i]->s.origin2;
            if (Vector2_distance(&last[i], &goal[i]) < GC_NEAR) near[i] = true, arrived++;
        }
    }
    FOR_LOOP(i, n) sum += path[i], most = MAX(most, path[i]);
    fprintf(stderr, "wc3_group_crossing: mean %.0f, most %.0f, 1.29.2 %.0f\n", sum / n, most, GC_RETAIL_MEAN);
    T_EQ(arrived, n);
    T_ASSERT(sum / n <= GC_RETAIL_MEAN * GC_BOUND);
}
#endif
