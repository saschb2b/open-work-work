#ifdef BZ_TESTS
/*
 * t_group_order_spread.c — GroupPointOrder's move spreads the group over a grid round the point, as 1.29.2 does (issue
 * #682).
 *
 * Measured in 1.29.2 on a flat map (docs/games/warcraft-3/group-order-spread.md): 12 Footmen given one GroupPointOrder
 * "move" end in a grid of 3 rows along the travel and 4 columns across it, 188 apart across and 142 along, mean 224
 * from the point, whatever shape they started in. Ordered one by one they end packed round it (86). The trigger's
 * GetOrderPointX reads the group's point for every unit, and the group walks at its slowest member's speed. Open Work
 * Work gave every unit the same point, so the group ended packed as if ordered one by one.
 *
 * Covered (the JASS native, then the real G_RunFrame scheduler): 12 Footmen get 12 distinct slots of mean distance
 * 224 that they stop on; three stand in one row across the travel; a mixed group walks at the Footman's speed and
 * every unit's issued point is the group's.
 */

#include <math.h>
#include "t_utils.h"
#include <string.h>
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

#define GS_FOOTMAN_RADIUS 31.0f // world units; the Footman's collision in 1.29.2's UnitBalance.slk
#define GS_KNIGHT_RADIUS 32.0f // world units; the Knight's
#define GS_FOOTMAN_SPEED 270.0f // world units/s; the Footman's speed
#define GS_KNIGHT_SPEED 350.0f // world units/s; the Knight's
#define GS_SPREAD 224.0f // world units; 1.29.2's mean distance of 12 Footmen from the group's point
#define GS_TOLERANCE 0.15f // fraction; the issue's bound on the spread
#define GS_SIDE 188.0f // world units; 1.29.2's spacing across the travel for Footmen (4 x 31 + 64)
#define GS_RUN_TICKS 200 // ticks of 100 ms; ample for the 1500-unit walk at 270/s
#define GS_CELLS 128 // pathmap cells per side; 4096 world units, room for the walk

static uint8_t gs_cells[GS_CELLS * GS_CELLS];

/* An empty 4096-unit world and the script: a block of Footmen, rows along x; when mixed, every second one is given
 * the Knight's size and speed. */
static uint32_t gs_reset(int rows, int cols, bool mixed) {
    char script[2048];
    uint32_t count = 0;

    reset_entities();
    setup_test_world();
    memset(gs_cells, 0, sizeof(gs_cells));
    CM_SetupTestPathmap(GS_CELLS, GS_CELLS, gs_cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-GS_CELLS * 16.0f, -GS_CELLS * 16.0f},
                                          .max = {GS_CELLS * 16.0f, GS_CELLS * 16.0f}));
    gi.ClearWorld();
    level.time = 1000;
    snprintf(script, sizeof(script),
             "globals\n"
             "  group gsGroup = null\n"
             "  integer gsIssued = 0\n"
             "  integer gsAtPoint = 0\n"
             "endglobals\n"
             "function gsOrder takes nothing returns nothing\n"
             "  call BJassAssert(GroupPointOrder(gsGroup, \"move\", 1000.0, 0.0), \"group order taken\")\n"
             "endfunction\n"
             "function gsOnIssued takes nothing returns nothing\n"
             "  set gsIssued = gsIssued + 1\n"
             "  if GetOrderPointX() == 1000.0 and GetOrderPointY() == 0.0 then\n"
             "    set gsAtPoint = gsAtPoint + 1\n"
             "  endif\n"
             "endfunction\n"
             "function gsCheck takes nothing returns nothing\n"
             "  call BJassAssert(gsIssued == 4, \"every unit issued\")\n"
             "  call BJassAssert(gsAtPoint == 4, \"GetOrderPointX/Y read the group's point\")\n"
             "endfunction\n"
             "function main takes nothing returns nothing\n"
             "  local trigger t = CreateTrigger()\n"
             "  local integer r = 0\n"
             "  local integer c\n"
             "  set gsGroup = CreateGroup()\n"
             "  loop\n"
             "    exitwhen r >= %d\n"
             "    set c = 0\n"
             "    loop\n"
             "      exitwhen c >= %d\n"
             "      call GroupAddUnit(gsGroup, CreateUnit(Player(0), 'hfoo', -1500.0 + (r - %d * 0.5) * 72.0, (c - %d * 0.5) * 72.0, 0.0))\n"
             "      set c = c + 1\n"
             "    endloop\n"
             "    set r = r + 1\n"
             "  endloop\n"
             "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
             "  call TriggerAddAction(t, function gsOnIssued)\n"
             "endfunction\n",
             rows, cols, rows - 1, cols - 1);
    T_ASSERT(run_test_jass(script));
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = g_edicts + i;
        bool const knight = mixed && count % 2; /* Knight-sized and Knight-fast: the fixture's data has no Knight */
        if (!ent->inuse || ent->class_id != MAKEFOURCC('h','f','o','o')) continue;
        ent->collision = knight ? GS_KNIGHT_RADIUS : GS_FOOTMAN_RADIUS;
        ent->unitinfo.MoveSpeed = knight ? GS_KNIGHT_SPEED : GS_FOOTMAN_SPEED;
        count++;
    }
    return count;
}

static void gs_call(cstring_t function) {
    jass_callbyname(level.vm, function, true);
    jass_runevents(level.vm);
    G_RunEvents(); /* the orders' events, published while the script ran */
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

static void gs_run_frame(void) {
    level.started = level.scriptsStarted = true;
    level.time += FRAMETIME;
    globals.RunFrame();
}

/* Each ordered unit's own target, and how many there are. */
static uint32_t gs_targets(vec2_t *out, edict_t **units) {
    uint32_t n = 0;
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = g_edicts + i;
        if (!ent->inuse || ent->class_id != MAKEFOURCC('h','f','o','o')) continue;
        T_NOT_NULL(ent->goalentity);
        if (!ent->goalentity) continue;
        units[n] = ent, out[n++] = ent->goalentity->s.origin2;
    }
    return n;
}

static float gs_mean_distance(vec2_t const *points, uint32_t n, vec2_t const *from) {
    float sum = 0;
    FOR_LOOP(i, n) sum += Vector2_distance(&points[i], from);
    return n ? sum / n : 0;
}

/* The issue's case: 12 Footmen in a 3 x 4 block get 12 distinct slots 224 from the point on average, and stop there. */
TEST(wc3_group_order_spread, twelve_footmen_spread_round_the_point) {
    vec2_t const point = { 1000.0f, 0.0f };
    vec2_t targets[12], ends[12];
    edict_t *units[12];
    uint32_t n;
    int tick;

    T_EQ(gs_reset(4, 3, false), 12u);
    gs_call("gsOrder");
    n = gs_targets(targets, units);
    T_EQ(n, 12u);
    FOR_LOOP(i, n) FOR_LOOP(j, i) T_ASSERT(Vector2_distance(&targets[i], &targets[j]) >= 2.0f * GS_FOOTMAN_RADIUS);
    T_FEQ(gs_mean_distance(targets, n, &point), GS_SPREAD, GS_SPREAD * GS_TOLERANCE);
    for (tick = 0; tick < GS_RUN_TICKS; tick++) {
        bool moving = false;
        gs_run_frame();
        FOR_LOOP(i, n) moving |= units[i]->movement != NULL;
        if (!moving) break;
    }
    T_ASSERT(tick < GS_RUN_TICKS);
    FOR_LOOP(i, n) ends[i] = units[i]->s.origin2;
    T_FEQ(gs_mean_distance(ends, n, &point), GS_SPREAD, GS_SPREAD * GS_TOLERANCE);
}

/* 1.29.2 stands two or three units in one row across the travel, 188 apart for Footmen. */
TEST(wc3_group_order_spread, three_footmen_stand_in_one_row_across) {
    vec2_t targets[3];
    edict_t *units[3];

    T_EQ(gs_reset(3, 1, false), 3u);
    gs_call("gsOrder");
    T_EQ(gs_targets(targets, units), 3u);
    FOR_LOOP(i, 3) {
        T_FEQ(targets[i].x, 1000.0f, 1.0f);
        T_FEQ(fabsf(targets[i].y), i == 1 ? 0.0f : GS_SIDE, 1.0f);
    }
}

/* A group walks at its slowest member's speed, and every unit's issued point, as triggers read it, is the group's. */
TEST(wc3_group_order_spread, a_mixed_group_keeps_the_footmans_pace_and_reports_the_point) {
    vec2_t targets[4];
    edict_t *units[4];

    T_EQ(gs_reset(2, 2, true), 4u);
    gs_call("gsOrder");
    T_EQ(gs_targets(targets, units), 4u);
    FOR_LOOP(i, 4) {
        T_NOT_NULL(units[i]->movement);
        if (units[i]->movement) T_FEQ(units[i]->movement->group_speed, GS_FOOTMAN_SPEED, 0.5f);
    }
    gs_call("gsCheck");
}
#endif
