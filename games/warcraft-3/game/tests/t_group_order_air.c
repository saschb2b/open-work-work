#ifdef BZ_TESTS
/*
 * t_group_order_air.c — a group of flyers stands as far apart as 1.29.2's: idle flyers with UnitBalance's repulse
 * push each other apart (issue #752).
 *
 * Measured in 1.29.2 on a flat map (docs/games/warcraft-3/flyer-repulse.md, tools/parity/probes/group-air.j and
 * repulse.j): four Gryphon Riders given one GroupPointOrder arrive in its grid 96 apart and drift to 150 apart, mean
 * 106 from the point; Gargoyles, Hippogryphs and Bat Riders the same; Frost Wyrms and Chimaeras (repulseParam 1) to 205,
 * mean 147. Two Gryphons made 40 apart part to 158 within a second; a Gryphon and a Frost Wyrm to 201; three Gryphons
 * in a column 40 apart to 144 on either side of the middle one, which stays. Gryphons of another player, a Footman
 * and a Gryphon flying past an idle one move nobody. Open Work Work used none of the repulse columns, so four
 * Gryphons stood 96 apart, mean 68.
 *
 * Covered through GroupPointOrder and the real G_RunFrame scheduler: the 2 x 2 groups of both repulseParams, a pair,
 * a pair of both parameters and a column made close together, and the inverses (another player's flyer, a flying
 * one, ground units without repulse).
 */

#include <math.h>
#include "t_utils.h"
#include <string.h>
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

#define GA_GRYPHON_RADIUS 8.0f // world units; the Gryphon Rider's collision in 1.29.2's UnitBalance.slk
#define GA_GRYPHON_SPEED 350.0f // world units/s; the Gryphon Rider's speed
#define GA_FOOTMAN_RADIUS 31.0f // world units; the Footman's collision
#define GA_APART_0 150.0f // world units; 1.29.2's spacing of four repulseParam 0 flyers once they stopped
#define GA_APART_1 205.0f // world units; four Frost Wyrms' (repulseParam 1)
#define GA_TOLERANCE 0.1f // fraction; 1.29.2's four types of repulseParam 0 ended 143 to 158 apart
#define GA_RUN_TICKS 200 // ticks of 100 ms; ample for the 2500-unit flight at 350/s
#define GA_SETTLE_TICKS 30 // ticks of 100 ms; 1.29.2's flyers stopped drifting within 2 s of arriving
#define GA_PAIR 158.0f // world units; 1.29.2's Gryphon pair made 40 apart, a second later and from then on
#define GA_PAIR_MIXED 201.0f // world units; 1.29.2's Gryphon and Frost Wyrm made 40 apart
#define GA_COLUMN 144.0f // world units; 1.29.2's three Gryphons made in a column 40 apart, each from the middle one
#define GA_PAIR_SHIFT 5.0f // world units; how far a parted pair's middle may move: 1.29.2's moved 4
#define GA_PASS_TICKS 40 // ticks of 100 ms; the passing Gryphon's 1200-unit flight at 350/s, and a little
#define GA_CELLS 128 // pathmap cells per side; 4096 world units, room for the flight

static uint8_t ga_cells[GA_CELLS * GA_CELLS];

/* An empty 4096-unit world, then the script's units; answers how many units of class_id there are, each given the
 * retail collision and speed the fixture's rows lack. */
static uint32_t ga_reset(cstring_t body, uint32_t class_id) {
    char script[2048];
    uint32_t count = 0;

    reset_entities();
    setup_test_world();
    memset(ga_cells, 0, sizeof(ga_cells));
    CM_SetupTestPathmap(GA_CELLS, GA_CELLS, ga_cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-GA_CELLS * 16.0f, -GA_CELLS * 16.0f},
                                          .max = {GA_CELLS * 16.0f, GA_CELLS * 16.0f}));
    gi.ClearWorld();
    level.time = 1000;
    snprintf(script, sizeof(script),
             "globals\n"
             "  group gaGroup = null\n"
             "endglobals\n"
             "function gaOrder takes nothing returns nothing\n"
             "  call BJassAssert(GroupPointOrder(gaGroup, \"move\", 1000.0, 0.0), \"group order taken\")\n"
             "endfunction\n"
             "function main takes nothing returns nothing\n"
             "  set gaGroup = CreateGroup()\n"
             "%s"
             "endfunction\n",
             body);
    T_ASSERT(run_test_jass(script));
    FOR_LOOP(i, globals.num_edicts) {
        edict_t *ent = g_edicts + i;
        bool const gryphon = ent->class_id == MAKEFOURCC('h','g','r','y');
        if (!ent->inuse || ent->class_id != class_id) continue;
        if (gryphon) T_ASSERT(ent->aiflags & AI_FLYING);
        ent->collision = gryphon ? GA_GRYPHON_RADIUS : GA_FOOTMAN_RADIUS;
        ent->unitinfo.MoveSpeed = GA_GRYPHON_SPEED;
        count++;
    }
    return count;
}

static void ga_call(cstring_t function) {
    jass_callbyname(level.vm, function, true);
    jass_runevents(level.vm);
    G_RunEvents();
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

static void ga_run(int ticks) {
    level.started = level.scriptsStarted = true;
    FOR_LOOP(i, ticks) level.time += FRAMETIME, globals.RunFrame();
}

/* The units of class_id, in edict order. */
static uint32_t ga_units(edict_t **out, uint32_t class_id) {
    uint32_t n = 0;
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].class_id == class_id) out[n++] = g_edicts + i;
    return n;
}

/* Four Gryphons in a 2 x 2 block 2500 west of the point, their rows given repulseParam `param`, ordered as one group,
 * flown until they stopped, then left standing for the drift: each one's nearest neighbour ends `apart` away, and
 * their mean distance from the point is half the square's diagonal. */
static void ga_expect_square(float param, float apart) {
    static UnitBalance_t rows[4]; /* static: the units point at them until the next test's reset frees them */
    vec2_t const point = { 1000.0f, 0.0f };
    edict_t *units[4];
    float mean = 0, half = apart * sqrtf(0.5f);
    int tick;

    T_EQ(ga_reset("  call GroupAddUnit(gaGroup, CreateUnit(Player(0), 'hgry', -1500.0, -36.0, 0.0))\n"
                  "  call GroupAddUnit(gaGroup, CreateUnit(Player(0), 'hgry', -1500.0, 36.0, 0.0))\n"
                  "  call GroupAddUnit(gaGroup, CreateUnit(Player(0), 'hgry', -1572.0, -36.0, 0.0))\n"
                  "  call GroupAddUnit(gaGroup, CreateUnit(Player(0), 'hgry', -1572.0, 36.0, 0.0))\n",
                  MAKEFOURCC('h','g','r','y')), 4u);
    T_EQ(ga_units(units, MAKEFOURCC('h','g','r','y')), 4u);
    FOR_LOOP(i, 4) {
        T_EQ(units[i]->data.UnitBalance->repulse, 1);
        rows[i] = *units[i]->data.UnitBalance, rows[i].repulseParam = param, units[i]->data.UnitBalance = &rows[i];
    }
    ga_call("gaOrder");
    for (tick = 0; tick < GA_RUN_TICKS; tick++) {
        bool moving = false;
        ga_run(1);
        FOR_LOOP(i, 4) moving |= units[i]->movement != NULL;
        if (!moving) break;
    }
    T_ASSERT(tick < GA_RUN_TICKS);
    ga_run(GA_SETTLE_TICKS);
    FOR_LOOP(i, 4) {
        float near = 1e9f;
        FOR_LOOP(j, 4) if (j != i) near = MIN(near, Vector2_distance(&units[i]->s.origin2, &units[j]->s.origin2));
        T_FEQ(near, apart, apart * GA_TOLERANCE);
        mean += Vector2_distance(&units[i]->s.origin2, &point) / 4;
    }
    T_FEQ(mean, half, half * GA_TOLERANCE);
}

/* The issue's case: four Gryphon Riders (repulseParam 0) end 150 apart, mean 106 from the point, not 96 and 68. */
TEST(wc3_group_order_air, four_gryphons_end_150_apart) {
    ga_expect_square(0.0f, GA_APART_0);
}

/* A repulseParam 1 flyer, the Frost Wyrm's and Chimaera's, pushes to 205: Gryphons given the Frost Wyrm's parameter,
 * a cell no stock Gryphon has. */
TEST(wc3_group_order_air, four_repulse_param_1_flyers_end_205_apart) {
    ga_expect_square(1.0f, GA_APART_1);
}

/* Two Gryphons made 40 apart, the second given repulseParam `param`, left `ticks` frames: answers their distance, and
 * checks that both moved, along the line between them. */
static float ga_pair(float param, int ticks) {
    static UnitBalance_t row; /* static: the unit points at it until the next test's reset frees it */
    edict_t *units[2];

    T_EQ(ga_reset("  call CreateUnit(Player(0), 'hgry', 0.0, -20.0, 0.0)\n"
                  "  call CreateUnit(Player(0), 'hgry', 0.0, 20.0, 0.0)\n", MAKEFOURCC('h','g','r','y')), 2u);
    T_EQ(ga_units(units, MAKEFOURCC('h','g','r','y')), 2u);
    row = *units[1]->data.UnitBalance, row.repulseParam = param, units[1]->data.UnitBalance = &row;
    ga_run(ticks);
    T_FEQ(units[0]->s.origin2.x, 0.0f, 0.5f);
    T_FEQ(units[1]->s.origin2.x, 0.0f, 0.5f);
    T_ASSERT(units[0]->s.origin2.y < -21.0f && units[1]->s.origin2.y > 21.0f);
    return Vector2_distance(&units[0]->s.origin2, &units[1]->s.origin2);
}

/* Two Gryphons made 40 apart part within a second, as 1.29.2's reached 158, and stop there, their middle where it
 * was: 1.29.2's ended at -84 and 76. */
TEST(wc3_group_order_air, two_gryphons_made_close_part_within_a_second) {
    edict_t *units[2];

    T_FEQ(ga_pair(0.0f, 10), GA_PAIR, GA_PAIR * GA_TOLERANCE);
    T_FEQ(ga_pair(0.0f, GA_SETTLE_TICKS), GA_PAIR, GA_PAIR * GA_TOLERANCE);
    T_EQ(ga_units(units, MAKEFOURCC('h','g','r','y')), 2u);
    T_FEQ((units[0]->s.origin2.y + units[1]->s.origin2.y) / 2, 0.0f, GA_PAIR_SHIFT);
}

/* A Gryphon and a repulseParam 1 flyer part to the larger distance, as 1.29.2's Gryphon and Frost Wyrm reached 201. */
TEST(wc3_group_order_air, a_gryphon_and_a_repulse_param_1_flyer_part_to_the_larger_distance) {
    T_FEQ(ga_pair(1.0f, GA_SETTLE_TICKS), GA_PAIR_MIXED, GA_PAIR_MIXED * GA_TOLERANCE);
}

/* Three Gryphons made in a column 40 apart: the middle one stays, the others part to 144 from it, as in 1.29.2. */
TEST(wc3_group_order_air, a_column_of_three_parts_round_the_middle_one) {
    edict_t *units[3];

    T_EQ(ga_reset("  call CreateUnit(Player(0), 'hgry', 0.0, -20.0, 0.0)\n"
                  "  call CreateUnit(Player(0), 'hgry', 0.0, 20.0, 0.0)\n"
                  "  call CreateUnit(Player(0), 'hgry', 0.0, 60.0, 0.0)\n", MAKEFOURCC('h','g','r','y')), 3u);
    T_EQ(ga_units(units, MAKEFOURCC('h','g','r','y')), 3u);
    ga_run(GA_SETTLE_TICKS);
    T_FEQ(units[1]->s.origin2.y, 20.0f, GA_PAIR_SHIFT);
    T_FEQ(units[1]->s.origin2.y - units[0]->s.origin2.y, GA_COLUMN, GA_COLUMN * GA_TOLERANCE);
    T_FEQ(units[2]->s.origin2.y - units[1]->s.origin2.y, GA_COLUMN, GA_COLUMN * GA_TOLERANCE);
}

/* Inverse: a Gryphon of another player does not push, as 1.29.2's Neutral Passive one did not. */
TEST(wc3_group_order_air, gryphons_of_two_players_stay) {
    edict_t *units[2];

    T_EQ(ga_reset("  call CreateUnit(Player(0), 'hgry', 0.0, -20.0, 0.0)\n"
                  "  call CreateUnit(Player(1), 'hgry', 0.0, 20.0, 0.0)\n", MAKEFOURCC('h','g','r','y')), 2u);
    T_EQ(ga_units(units, MAKEFOURCC('h','g','r','y')), 2u);
    ga_run(GA_SETTLE_TICKS);
    T_FEQ(units[0]->s.origin2.y, -20.0f, 0.01f);
    T_FEQ(units[1]->s.origin2.y, 20.0f, 0.01f);
}

/* Inverse: a Gryphon flying past an idle one 40 to its side keeps its line, and the idle one stays, as in 1.29.2. */
TEST(wc3_group_order_air, a_flying_gryphon_moves_nobody) {
    edict_t *units[2];

    T_EQ(ga_reset("  call CreateUnit(Player(0), 'hgry', 0.0, 0.0, 0.0)\n"
                  "  call IssuePointOrder(CreateUnit(Player(0), 'hgry', -600.0, 40.0, 0.0), \"move\", 600.0, 40.0)\n",
                  MAKEFOURCC('h','g','r','y')), 2u);
    T_EQ(ga_units(units, MAKEFOURCC('h','g','r','y')), 2u);
    T_NOT_NULL(units[1]->movement);
    FOR_LOOP(tick, GA_PASS_TICKS) {
        ga_run(1);
        if (units[1]->movement) T_FEQ(units[1]->s.origin2.y, 40.0f, 0.5f);
        T_FEQ(Vector2_len(&units[0]->s.origin2), 0.0f, 0.01f);
    }
    T_ASSERT(units[1]->s.origin2.x > 500.0f);
}

/* Inverse: ground units without repulse neither push nor are pushed, by each other or by a Gryphon over them, as
 * 1.29.2's Footman under a Gryphon 40 away. */
TEST(wc3_group_order_air, footmen_without_repulse_stay) {
    edict_t *units[2], *gryphon[1];

    T_EQ(ga_reset("  call CreateUnit(Player(0), 'hfoo', 0.0, -40.0, 0.0)\n"
                  "  call CreateUnit(Player(0), 'hfoo', 0.0, 40.0, 0.0)\n"
                  "  call CreateUnit(Player(0), 'hgry', 0.0, 80.0, 0.0)\n", MAKEFOURCC('h','f','o','o')), 2u);
    T_EQ(ga_units(units, MAKEFOURCC('h','f','o','o')), 2u);
    T_EQ(ga_units(gryphon, MAKEFOURCC('h','g','r','y')), 1u);
    ga_run(GA_SETTLE_TICKS);
    T_FEQ(units[0]->s.origin2.y, -40.0f, 0.01f);
    T_FEQ(units[1]->s.origin2.y, 40.0f, 0.01f);
    T_FEQ(gryphon[0]->s.origin2.y, 80.0f, 0.01f);
}
#endif
