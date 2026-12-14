#ifdef BZ_TESTS
/*
 * t_move_crowd_settle.c — units ordered onto one point stop round it, as 1.29.2 does (issue #681).
 *
 * Measured in 1.29.2 (tools/parity/probes/routes.j, docs/games/warcraft-3/route-traces.md): 12 Footmen ordered one by
 * one to one point walk at most 430 units more once within 300 of it, stop 1 to 4 s later with no order left, and end
 * in a cluster of mean radius 86 round it. Open Work Work's outer Footmen kept walking round the crowd for 12 to 40 s:
 * Move settled only within a step, a radius and a margin of the point, which a crowd never lets them reach.
 *
 * Covered (real G_RunFrame scheduler, "move" point orders): a 3 x 4 block of Footmen 72 apart ordered one by one to a
 * point 2000 away has, 5 s after the first comes within 300, every Footman stopped with no order within 300 of it.
 */

#include <math.h>
#include "t_utils.h"
#include <string.h>
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

#define CS_RADIUS 16.0f // world units; Footman collision size
#define CS_SPEED 270.0f // world units/s; Footman move speed
#define CS_TURN 0.6f // radians per 0.03 s movement update; Footman turnRate
#define CS_SPACING 72.0f // world units; the block's spacing, the probe's s2 and s7
#define CS_WALK 2000.0f // world units; from the block's middle to the point
#define CS_NEAR 300.0f // world units; route_probe.py's NEAR: a unit this close has arrived in its leg
#define CS_SETTLE_TICKS 50 // ticks of 100 ms; retail stops every Footman within 4 s of its first coming near
#define CS_RUN_TICKS 300 // ticks of 100 ms; ample for 2000 units at 270/s
#define CS_CELLS 128 // pathmap cells per side; 4096 world units, room for the walk

enum { CS_ROWS = 3, CS_COLS = 4, CS_COUNT = CS_ROWS * CS_COLS };

static uint8_t cs_cells[CS_CELLS * CS_CELLS];

/* A Footman-sized unit of player 0 the scheduler drives with the production callbacks. */
static edict_t *cs_unit(float x, float y) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, y);
    ent->svflags |= SVF_MONSTER;
    ent->movetype = MOVETYPE_STEP;
    ent->collision = CS_RADIUS;
    ent->unitinfo.MoveSpeed = CS_SPEED;
    ent->unitinfo.TurnSpeed = CS_TURN;
    ent->s.model = 1; /* IS_HOLLOW requires a model */
    ent->stand = unit_stand;
    ent->think = monster_think;
    ent->die = unit_die;
    gi.LinkEntity(ent);
    unit_stand(ent);
    return ent;
}

static void cs_run_frame(void) {
    level.started = level.scriptsStarted = true;
    level.time += FRAMETIME;
    globals.RunFrame();
}

/* An empty 4096-unit world with a script loaded, so the scheduler's JASS events run as in a game. */
static void cs_reset(void) {
    reset_entities();
    setup_test_world();
    memset(cs_cells, 0, sizeof(cs_cells));
    CM_SetupTestPathmap(CS_CELLS, CS_CELLS, cs_cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-CS_CELLS * 16.0f, -CS_CELLS * 16.0f},
                                          .max = {CS_CELLS * 16.0f, CS_CELLS * 16.0f}));
    gi.ClearWorld();
    level.time = 1000;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
}

static bool cs_moving(edict_t const *ent) {
    return ent->currentmove && strcmp(ent->currentmove->animation, "stand") != 0;
}

TEST(wc3_move_crowd_settle, a_block_ordered_onto_one_point_stops_round_it) {
    vec2_t const goal = { CS_WALK * 0.5f, 0.0f };
    edict_t *units[CS_COUNT];
    int first_near = -1, tick;

    cs_reset();
    FOR_LOOP(i, CS_COUNT)
        units[i] = cs_unit(-CS_WALK * 0.5f + ((float)(i % CS_COLS) - 1.5f) * CS_SPACING,
                           ((float)(i / CS_COLS) - 1.0f) * CS_SPACING);
    FOR_LOOP(i, CS_COUNT)
        T_ASSERT(unit_issueorder(units[i], "move", &goal));
    for (tick = 0; tick < CS_RUN_TICKS; tick++) {
        cs_run_frame();
        FOR_LOOP(i, CS_COUNT)
            if (first_near < 0 && Vector2_distance(&units[i]->s.origin2, &goal) <= CS_NEAR)
                first_near = tick;
        if (first_near >= 0 && tick >= first_near + CS_SETTLE_TICKS)
            break;
    }
    T_ASSERT(first_near >= 0);
    FOR_LOOP(i, CS_COUNT) {
        float const distance = Vector2_distance(&units[i]->s.origin2, &goal);
        if (cs_moving(units[i]) || units[i]->movement || distance > CS_NEAR)
            fprintf(stderr, "  footman %d: %.0f from the point, %s, %s\n", (int)i, distance,
                    cs_moving(units[i]) ? units[i]->currentmove->animation : "stand",
                    units[i]->movement ? "still moving" : "move done");
        T_ASSERT(!cs_moving(units[i]));
        T_NULL(units[i]->movement); /* unit_stand ends the Move; GetUnitCurrentOrder's own lag is #683 */
        T_ASSERT(distance <= CS_NEAR);
    }
}
#endif
