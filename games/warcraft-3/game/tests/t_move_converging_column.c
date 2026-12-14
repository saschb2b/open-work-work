#ifdef BZ_TESTS
/*
 * t_move_converging_column.c — a block of Footmen each ordered to one point loses the time 1.29.2's does while it
 * files into a column (issue #718, docs/games/warcraft-3/move-yield.md).
 *
 * Measured in 1.29.2 on a flat map (tools/parity/probes/move-converge.j, scene v1): 12 Footmen in a 4 x 3 block 72
 * apart round (-1500, 0), each ordered on its own to (2000, 0): 9 come within 300 of it after 11.6 to 14.6 s, 13.2 s on
 * average, and three stop in the crowd short of that. On the way 10 of them stand 0.4 to 0.7 s, some again and again,
 * while another steps round them. Open Work Work's never stood, and came within 300 after 12.2 s on average.
 *
 * Covered through IssuePointOrder and the real G_RunFrame scheduler: at least 9 come within 300, their mean time is
 * within a second of 1.29.2's, and at least 6 of the 12 stand 0.4 s or more on the way (1.29.2: 10, in 22 stands).
 * Without the stands the mean alone stays inside the second (12.3 s), so the count is what fails.
 */

#include <math.h>
#include "t_utils.h"
#include <string.h>
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

#define CC_CELLS 160 // pathmap cells per side; 5120 world units, room for the walk
#define CC_TICKS 250 // ticks of 100 ms; 25 s, past 1.29.2's last arrival (14.6 s)
#define CC_NEAR 300.0f // world units; the probe's "come within" distance of the point
#define CC_RETAIL_MEAN 13.2f // seconds; 1.29.2's mean time for the 12 to come within 300
#define CC_BOUND 1.0f // seconds; the issue's bound on the mean
#define CC_COUNT 12 // Footmen
#define CC_NEAR_MIN 9 // Footmen; 1.29.2's that came within CC_NEAR, the other three stopping in the crowd
#define CC_STAND 4 // ticks of 100 ms; the shortest stand 1.29.2's Footmen made on the way (0.4 s)
#define CC_FAR 400.0f // world units; a stand this far from the point is on the way, not in the crowd round it
#define CC_STILL 1.0f // world units per tick; a Footman moving less stands
#define CC_STOOD_MIN 6 // Footmen; 1.29.2 had 10 of 12 stand on the way at least once, Open Work Work's none

static uint8_t cc_cells[CC_CELLS * CC_CELLS];

TEST(wc3_move_converging_column, a_block_ordered_one_by_one_reaches_the_point_as_1_29_2s_does) {
    edict_t *units[CC_COUNT];
    vec2_t const goal = { 2000.0f, 0.0f };
    float near[CC_COUNT], sum = 0;
    vec2_t last[CC_COUNT];
    uint32_t n = 0, arrived = 0, run[CC_COUNT] = { 0 }, stood = 0, stands = 0;

    reset_entities();
    setup_test_world();
    memset(cc_cells, 0, sizeof(cc_cells));
    CM_SetupTestPathmap(CC_CELLS, CC_CELLS, cc_cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-CC_CELLS * 16.0f, -CC_CELLS * 16.0f},
                                          .max = {CC_CELLS * 16.0f, CC_CELLS * 16.0f}));
    gi.ClearWorld();
    level.time = 1000;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  loop\n"
        "    exitwhen i > 11\n"
        "    call CreateUnit(Player(0), 'hfoo', -1500.0 + (i / 3 - 1.5) * 72.0, (i - i / 3 * 3 - 1) * 72.0, 0.0)\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "endfunction\n"));
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = g_edicts + i;
        if (!ent->inuse || ent->class_id != MAKEFOURCC('h','f','o','o') || n >= CC_COUNT) continue;
        ent->collision = 31.0f, ent->unitinfo.MoveSpeed = 270.0f;
        near[n] = -1.0f, last[n] = ent->s.origin2, units[n++] = ent;
    }
    T_EQ(n, (uint32_t)CC_COUNT);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local group g = CreateGroup()\n"
        "  local unit u\n"
        "  call GroupEnumUnitsOfPlayer(g, Player(0), null)\n"
        "  loop\n"
        "    set u = FirstOfGroup(g)\n"
        "    exitwhen u == null\n"
        "    call GroupRemoveUnit(g, u)\n"
        "    call BJassAssert(IssuePointOrder(u, \"move\", 2000.0, 0.0), \"ordered\")\n"
        "  endloop\n"
        "endfunction\n"));
    for (int tick = 1; tick <= CC_TICKS && arrived < n; tick++) {
        level.started = level.scriptsStarted = true;
        level.time += FRAMETIME;
        globals.RunFrame();
        FOR_LOOP(i, n) {
            float const dist = Vector2_distance(&units[i]->s.origin2, &goal);
            bool const still = tick > 1 && dist > CC_FAR && Vector2_distance(&units[i]->s.origin2, &last[i]) < CC_STILL;
            if (near[i] < 0 && dist <= CC_NEAR)
                near[i] = tick * FRAMETIME / 1000.0f, sum += near[i], arrived++;
            if (!still && run[i] >= CC_STAND)
                stands++, stood |= 1u << i;
            run[i] = still ? run[i] + 1 : 0, last[i] = units[i]->s.origin2;
        }
    }
    uint32_t nstood = 0;
    FOR_LOOP(i, n) nstood += !!(stood & (1u << i));
    fprintf(stderr, "wc3_move_converging_column: %u near, mean %.1f s, 1.29.2 %.1f s; %u stands, %u stood\n", arrived,
            arrived ? sum / arrived : 0.0f, CC_RETAIL_MEAN, stands, nstood);
    T_ASSERT(arrived >= CC_NEAR_MIN);
    T_ASSERT(nstood >= CC_STOOD_MIN);
    T_ASSERT(arrived && fabsf(sum / arrived - CC_RETAIL_MEAN) <= CC_BOUND);
}
#endif
