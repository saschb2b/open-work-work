#ifdef BZ_TESTS
/*
 * t_group_gap.c -- a group that walks by one order gets through a gap in a wall (#3397,
 * docs/games/warcraft-3/formation-movement.md#through-a-gap).
 *
 * Measured in 1.29.2 with tools/parity/probes/group-gap.j: Footmen six abreast and 80 apart, 500 before a wall 384 thick,
 * every twelve of them on one GroupPointOrder to a point behind it. All of them file through without a break, whatever the
 * order is. Ours stood still in the gap to wait for the ones behind, who could not get past them: 5 of 24 came through 128
 * in 21 s, and no more after that.
 */
#include <math.h>
#include <string.h>
#include "t_utils.h"
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

#define GGP_CELLS 256 // pathmap cells per side; 8192 world units, room for the walk to x 2600
#define GGP_MOST 24 // Footmen; two orders of twelve
#define GGP_FAR_SIDE 450.0f // world units; the probe counts a Footman as through past this x, 66 behind the wall
#define GGP_BOUND 6.0f // seconds later than 1.29.2's last one that ours may be; those that got stuck never came through

/* One of the probe's lanes. */
typedef struct {
    cstring_t order; /* what the script orders them */
    uint32_t men;
    float low, high; /* y of the walls on either side */
    float last; /* s; when 1.29.2's last one was through */
} ggpLane_t;

static ggpLane_t const ggp_lanes[] = {
    { .order = "move", .men = 12, .low = -32, .high = 64, .last = 14.7f },
    { .order = "move", .men = 12, .low = -64, .high = 64, .last = 10.5f },
    { .order = "move", .men = 24, .low = -64, .high = 64, .last = 15.4f },
    { .order = "move", .men = 24, .low = -96, .high = 96, .last = 13.9f },
    { .order = "attack", .men = 12, .low = -64, .high = 64, .last = 9.4f },
};
static uint8_t ggp_cells[GGP_CELLS * GGP_CELLS];

/* An empty world with the lane's wall from x 0 to 384. */
static void ggp_world(ggpLane_t const *lane) {
    float const side = GGP_CELLS * 16.0f;
    memset(ggp_cells, 0, sizeof(ggp_cells));
    FOR_LOOP(row, GGP_CELLS) {
        float const y = row * 32.0f + 16.0f - side;
        if (y < lane->low || y > lane->high) FOR_LOOP(col, 12) ggp_cells[row * GGP_CELLS + GGP_CELLS / 2 + col] = 255;
    }
    CM_SetupTestPathmap(GGP_CELLS, GGP_CELLS, ggp_cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { -side, -side }, .max = { side, side }));
    gi.ClearWorld();
}

/* The lane's Footmen, made and ordered by a script. */
static uint32_t ggp_men(ggpLane_t const *lane, edict_t **men) {
    char src[1024];
    uint32_t n = 0;
    snprintf(src, sizeof(src), "function main takes nothing returns nothing\n"
             "  local integer i = 0\n"
             "  loop\n"
             "    exitwhen i == %u\n"
             "    call CreateUnit(Player(0), 'hfoo', -500.0 - 80.0 * (i / 6), -200.0 + 80.0 * (i - i / 6 * 6), 0.0)\n"
             "    set i = i + 1\n"
             "  endloop\n"
             "endfunction\n", lane->men);
    T_ASSERT(run_test_jass(src));
    FILTER_EDICTS(it, it->inuse && it->class_id == MAKEFOURCC('h','f','o','o') && n < GGP_MOST) {
        it->collision = 31.0f, it->unitinfo.MoveSpeed = 270.0f;
        men[n++] = it;
    }
    snprintf(src, sizeof(src), "function order takes real x0, real x1 returns nothing\n"
             "  local group all = CreateGroup()\n"
             "  local group twelve = CreateGroup()\n"
             "  local unit u\n"
             "  call GroupEnumUnitsOfPlayer(all, Player(0), null)\n"
             "  loop\n"
             "    set u = FirstOfGroup(all)\n"
             "    exitwhen u == null\n"
             "    call GroupRemoveUnit(all, u)\n"
             "    if GetUnitX(u) > x0 and GetUnitX(u) < x1 then\n"
             "      call GroupAddUnit(twelve, u)\n"
             "    endif\n"
             "  endloop\n"
             "  call GroupPointOrder(twelve, \"%s\", 2600.0, 0.0)\n"
             "endfunction\n"
             "function main takes nothing returns nothing\n"
             "  call order(-620.0, 0.0)\n"
             "  call order(-2000.0, -620.0)\n"
             "endfunction\n", lane->order);
    T_ASSERT(run_test_jass(src));
    return n;
}

TEST(wc3_group_gap, a_group_files_through_as_1_29_2s_does) {
    FOR_LOOP(l, sizeof(ggp_lanes) / sizeof(*ggp_lanes)) {
        ggpLane_t const *lane = ggp_lanes + l;
        edict_t *men[GGP_MOST];
        uint32_t through = 0, tick = 0;
        reset_entities();
        setup_test_world();
        ggp_world(lane);
        level.time = 1000;
        T_EQ(ggp_men(lane, men), lane->men);
        level.started = level.scriptsStarted = true;
        for (; through < lane->men && tick * FRAMETIME < (lane->last + GGP_BOUND) * 1000; tick++) {
            level.time += FRAMETIME;
            globals.RunFrame();
            through = 0;
            FOR_LOOP(i, lane->men) through += men[i]->s.origin2.x > GGP_FAR_SIDE;
        }
        fprintf(stderr, "wc3_group_gap %s, %u through %.0f: %u in %.1f s, 1.29.2 %.1f\n", lane->order, lane->men,
                lane->high - lane->low, through, tick * FRAMETIME / 1000.0f, lane->last);
        T_EQ(through, lane->men);
    }
}
#endif
