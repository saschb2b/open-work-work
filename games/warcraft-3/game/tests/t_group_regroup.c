#ifdef BZ_TESTS
/*
 * t_group_regroup.c — a group whose member trails far behind waits for it on the way, as 1.29.2's does (issue #718,
 * docs/games/warcraft-3/formation-movement.md).
 *
 * Measured in 1.29.2 on a flat map (tools/parity/probes/group-regroup.j): four Footmen side by side 72 apart at
 * x -1500 and a fifth on the line behind them, all given one GroupPointOrder to (3000, 0). With the fifth 1000 behind
 * (scene q4), the four walk on for 3.5 s, then stand 0.7 to 1.9 s until it is 592 behind and walk on with it. With it
 * 1500 behind (q5) they never wait, nor with it 300 or 600 behind. Open Work Work's four never waited.
 *
 * Covered through the GroupPointOrder native and the real G_RunFrame scheduler: in the 1000 scene the four walk the
 * first 3 s, at least three of them stand 1 s or more after that, and the gap once they walk on again is within 60 of
 * 1.29.2's 592; in the 1500 scene none stands that long. A stand counts from 0.7 s: shorter ones are a walker
 * standing aside while another steps round it (move-yield.md), which 1.29.2's Footmen made here too.
 */

#include <math.h>
#include "t_utils.h"
#include <string.h>
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

#define RG_CELLS 256 // pathmap cells per side; 8192 world units, room for the walk to x 3000
#define RG_FRONT 4 // Footmen side by side at the front
#define RG_TICKS 90 // ticks of 100 ms; 9 s, past 1.29.2's last stand in q4 (6.0 s)
#define RG_GRACE 30 // ticks of 100 ms; 1.29.2's four walked 3.5 s before the first stood
#define RG_STILL 1.0f // world units per tick; a Footman moving less stands
#define RG_LONG 7 // ticks of 100 ms; a stand this long is a wait, not a step-round yield (MOVE_YIELD_TIME, 0.6 s)
#define RG_STOOD 10 // ticks of 100 ms; 1.29.2's f0, f2 and f3 stood 1.4 to 1.9 s in q4, f1 0.7 s
#define RG_STOOD_MIN 3 // Footmen that stand RG_STOOD or more in q4
#define RG_GAP 592.0f // world units; the four's centre ahead of the fifth once they walked on, q4, 6.0 to 9.0 s
#define RG_GAP_BOUND 60.0f // world units; the issue's tolerance on that gap
#define RG_THERE 5.0f // world units from its place at which a Footman has got there; it steps onto a free one exactly

static uint8_t rg_cells[RG_CELLS * RG_CELLS];

typedef struct {
    int stood[RG_FRONT]; /* ticks each front Footman stood in stands of RG_LONG or more */
    int first; /* tick the first such stand began, 0 for none */
    float gap; /* the four's centre x ahead of the fifth's at the last tick */
} rgResult_t;

static void rg_frame(void) {
    level.started = level.scriptsStarted = true;
    level.time += FRAMETIME;
    globals.RunFrame();
}

/* Four Footmen at the front and one 'behind' units behind them on y 0 (units[RG_FRONT]), one GroupPointOrder to
 * (to, 0). */
static bool rg_setup(float behind, float to, edict_t **units) {
    char src[1024];
    uint32_t n = 0;

    reset_entities();
    setup_test_world();
    memset(rg_cells, 0, sizeof(rg_cells));
    CM_SetupTestPathmap(RG_CELLS, RG_CELLS, rg_cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-RG_CELLS * 16.0f, -RG_CELLS * 16.0f},
                                          .max = {RG_CELLS * 16.0f, RG_CELLS * 16.0f}));
    gi.ClearWorld();
    level.time = 1000;
    snprintf(src, sizeof(src), "function main takes nothing returns nothing\n"
             "  local integer i = 0\n"
             "  loop\n"
             "    exitwhen i > 3\n"
             "    call CreateUnit(Player(0), 'hfoo', -1500.0, -108.0 + i * 72.0, 0.0)\n"
             "    set i = i + 1\n"
             "  endloop\n"
             "  call CreateUnit(Player(0), 'hfoo', %.1f, 0.0, 0.0)\n"
             "endfunction\n", -1500.0f - behind);
    T_ASSERT(run_test_jass(src));
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = g_edicts + i;
        if (!ent->inuse || ent->class_id != MAKEFOURCC('h','f','o','o') || n > RG_FRONT) continue;
        ent->collision = 31.0f, ent->unitinfo.MoveSpeed = 270.0f;
        units[n++] = ent;
    }
    T_EQ(n, (uint32_t)RG_FRONT + 1);
    if (n != RG_FRONT + 1)
        return false;
    snprintf(src, sizeof(src), "function main takes nothing returns nothing\n"
             "  local group g = CreateGroup()\n"
             "  call GroupEnumUnitsOfPlayer(g, Player(0), null)\n"
             "  call BJassAssert(GroupPointOrder(g, \"move\", %.1f, 0.0), \"ordered\")\n"
             "endfunction\n", to);
    T_ASSERT(run_test_jass(src));
    return true;
}

/* rg_setup, then RG_TICKS of the walk, timing the front's stands. */
static rgResult_t rg_run(float behind) {
    edict_t *units[RG_FRONT + 1];
    vec2_t last[RG_FRONT];
    int run[RG_FRONT] = { 0 };
    rgResult_t r = { 0 };

    if (!rg_setup(behind, 3000.0f, units))
        return r;
    FOR_LOOP(i, RG_FRONT) last[i] = units[i]->s.origin2;
    for (int tick = 1; tick <= RG_TICKS + 1; tick++) {
        rg_frame();
        FOR_LOOP(i, RG_FRONT) {
            bool const still = tick <= RG_TICKS && Vector2_distance(&units[i]->s.origin2, &last[i]) < RG_STILL;
            if (!still && run[i] >= RG_LONG)
                r.stood[i] += run[i], r.first = r.first && r.first < tick - run[i] ? r.first : tick - run[i];
            run[i] = still ? run[i] + 1 : 0, last[i] = units[i]->s.origin2;
        }
    }
    FOR_LOOP(i, RG_FRONT) r.gap += units[i]->s.origin2.x / RG_FRONT;
    r.gap -= units[RG_FRONT]->s.origin2.x;
    fprintf(stderr, "wc3_group_regroup %.0f behind: stood %d %d %d %d ticks, first at tick %d, gap %.0f\n", behind,
            r.stood[0], r.stood[1], r.stood[2], r.stood[3], r.first, r.gap);
    return r;
}

TEST(wc3_group_regroup, the_front_waits_for_a_member_1000_behind) {
    rgResult_t const r = rg_run(1000.0f);
    int stood = 0;
    FOR_LOOP(i, RG_FRONT) stood += r.stood[i] >= RG_STOOD;
    T_ASSERT(!r.first || r.first > RG_GRACE); /* 1.29.2's walked 3.5 s first */
    T_ASSERT(stood >= RG_STOOD_MIN);
    T_ASSERT(fabsf(r.gap - RG_GAP) <= RG_GAP_BOUND);
}

TEST(wc3_group_regroup, the_front_does_not_wait_for_a_member_1500_behind) {
    rgResult_t const r = rg_run(1500.0f);
    T_EQ(r.first, 0); /* 1.29.2's never waited */
}

/* The wait may catch the front a step or two short of its places. Everyone gets there once the last one has come up.
 * Fix (#3397): the wait counted as being stuck beside the goal, so their orders ended where they stood. */
TEST(wc3_group_regroup, who_waits_beside_its_place_takes_it_afterwards) {
    for (float to = -580.0f; to <= -420.0f; to += 20.0f) {
        edict_t *units[RG_FRONT + 1];
        vec2_t place[RG_FRONT + 1];
        uint32_t there = 0;
        if (!rg_setup(1000.0f, to, units))
            return;
        FOR_LOOP(i, RG_FRONT + 1) place[i] = units[i]->goalentity->s.origin2;
        FOR_LOOP(tick, 2 * RG_TICKS) rg_frame();
        FOR_LOOP(i, RG_FRONT + 1) there += Vector2_distance(&units[i]->s.origin2, &place[i]) < RG_THERE;
        fprintf(stderr, "wc3_group_regroup to %.0f: %u of %u there\n", to, there, RG_FRONT + 1);
        T_EQ(there, (uint32_t)RG_FRONT + 1);
    }
}

/* A save taken before the wait keeps when the leg began (movement_t.leg_started, save version 202), so the loaded
 * front still waits 3.5 s after the order, not 3.5 s after the load. */
TEST(wc3_group_regroup, the_leg_start_survives_save_and_load) {
    cstring_t const filename = Test_TempPath("wc3-save-group-regroup.bin");
    edict_t *units[RG_FRONT + 1];
    uint32_t started;
    int tick, stood = 0;

    if (!rg_setup(1000.0f, 3000.0f, units))
        return;
    for (tick = 1; tick <= RG_GRACE - 10; tick++)
        rg_frame();
    T_NOT_NULL(units[0]->movement);
    if (!units[0]->movement)
        return;
    started = units[0]->movement->leg_started;
    T_ASSERT(WriteGame(filename));
    units[0]->movement->leg_started = level.time;
    T_ASSERT(ReadGame(filename));
    T_NOT_NULL(units[0]->movement);
    if (!units[0]->movement)
        return;
    T_EQ(units[0]->movement->leg_started, started);
    for (; tick <= RG_GRACE + 2 * RG_STOOD; tick++) {
        vec2_t const from = units[0]->s.origin2;
        rg_frame();
        stood += Vector2_distance(&units[0]->s.origin2, &from) < RG_STILL;
    }
    T_ASSERT(stood >= RG_LONG); /* waiting within 5 s of the order, as without the save */
    remove(filename);
}
#endif
