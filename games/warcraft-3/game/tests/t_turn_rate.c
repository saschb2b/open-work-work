#ifdef BZ_TESTS
/*
 * t_turn_rate.c — how fast a unit turns.
 *
 * Retail (Warcraft III.exe 1.29.2) moves units on a repeating 0.03 s timer and, in each of those updates, turns a
 * unit toward its heading by at most its UnitData turnRate in radians (0x8b00c0, 0x8b0ad0, 0x8b0b90; the timer's
 * period is the literal "0.03" parsed at 0x40d030 and started at 0x4ee0c0). Half a circle therefore takes
 * ceil(pi / turnRate) updates: 6, 0.18 s, for a Footman's 0.6, 32, 0.96 s, for a dragon's or a battleship's 0.1. The
 * updates fall at whole multiples of 30 ms of game time, so a 100 ms tick turns the three or four that fall in it.
 *
 * The engine turned turnRate radians per 100 ms simulation tick instead, 3.3 times slower (0.6 s and 3.2 s), which
 * since the attack facing gate also delayed every swing at a target behind the unit. Covered, through unit_facegoal:
 * the ticks half a circle takes at each turnRate 1.29.2 ships; the angle one tick turns; a row without turnRate
 * (structures, wards) turning as before; and a rate above half a circle a tick facing its target at once.
 */
#include "test.h"
#include "t_utils.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

#define TR_X 512.0f // world x; the turning unit's place, well inside the test world
#define TR_Y 512.0f // world y; the unit's and its goal's row, so the goal lies along angle 0
#define TR_AWAY 200.0f // world units; unit to the goal it turns toward
#define TR_LIMIT 64 // ticks; the bound of the wait loop, above the 32 the slowest turn took before the fix
#define TR_STEP 30.0f // ms; retail's movement update period, the time one turnRate of turning takes there

/* A Footman at TR_X looking along `angle` with a goal due east. A unit's turn rate lives in its UnitData row, which
 * the fixture's table has no turnRate column for, so the unit gets `row` as its own copy (0: a row without one). */
static edict_t *tr_unit(UnitData_t *row, float rate, float angle) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), TR_X, TR_Y);
    *row = *ent->data.UnitData;
    row->turnRate = rate;
    ent->data.UnitData = row;
    ent->unitinfo.TurnSpeed = rate; /* what spawn takes from the row */
    ent->s.angle = angle;
    ent->goalentity = alloc_test_unit(MAKEFOURCC('h','f','o','o'), TR_X + TR_AWAY, TR_Y);
    return ent;
}

/* How far the unit still has to turn to face its goal at angle 0. */
static float tr_off(edict_t const *ent) { return acosf(cosf(ent->s.angle)); }

/* Simulation ticks until the unit faces its goal, its turn beginning at game time 0 and each tick advancing game time
 * first as G_RunFrame does; 0 when it never does. */
static uint32_t tr_ticks(edict_t *ent) {
    level.time = 0;
    FOR_LOOP(i, TR_LIMIT) {
        level.time += FRAMETIME;
        unit_facegoal(ent);
        if (tr_off(ent) <= 0.001f) return i + 1;
    }
    return 0;
}

/* ceil(pi / turnRate) updates of 30 ms, in whole 100 ms ticks: 6, 7, 8, 16 and 32 updates end at 0.18 s, 0.21 s,
 * 0.24 s, 0.48 s and 0.96 s. */
TEST(wc3_turn_rate, half_a_circle_takes_retails_time) {
    static struct { float rate; uint32_t ticks; } const cases[] = {
        { 0.6f, 2 },
        { 0.5f, 3 },
        { 0.4f, 3 },
        { 0.2f, 5 },
        { 0.1f, 10 },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        UnitData_t row;

        reset_entities(); setup_test_world();
        T_EQ((uint32_t)ceilf(ceilf((float)M_PI / cases[i].rate) * TR_STEP / FRAMETIME), cases[i].ticks);
        T_EQ(tr_ticks(tr_unit(&row, cases[i].rate, (float)M_PI)), cases[i].ticks);
    }
    reset_entities(); setup_test_world();
}

/* The tick ending at 100 ms holds the updates at 30, 60 and 90 ms: 1.8 radians at 0.6, 0.3 at 0.1. */
TEST(wc3_turn_rate, a_tick_turns_what_retail_turns_in_the_same_time) {
    static float const rates[] = { 0.6f, 0.1f };
    FOR_LOOP(i, sizeof(rates) / sizeof(*rates)) {
        UnitData_t row;
        edict_t *ent;

        reset_entities(); setup_test_world();
        ent = tr_unit(&row, rates[i], (float)M_PI);
        level.time = FRAMETIME;
        unit_facegoal(ent);
        T_FEQ(tr_off(ent), (float)M_PI - rates[i] * 3, 0.001f);
        T_FEQ(ent->s.origin2.x, TR_X, 0.001f); /* it turns on the spot */
    }
    reset_entities(); setup_test_world();
}

/* A row without turnRate keeps the half radian a tick it had. */
TEST(wc3_turn_rate, a_row_without_a_turn_rate_turns_as_before) {
    UnitData_t row;
    edict_t *ent;

    reset_entities(); setup_test_world();
    ent = tr_unit(&row, 0.0f, (float)M_PI);
    unit_facegoal(ent);
    T_FEQ(tr_off(ent), (float)M_PI - 0.5f, 0.001f);
    reset_entities(); setup_test_world();
}

/* A map's turnRate of 1.1 is 3.3 radians in the three updates of the first tick, more than half a circle: the unit
 * faces its goal on the first tick from any side, and does not swing past it. */
TEST(wc3_turn_rate, a_rate_above_half_a_circle_a_tick_faces_at_once) {
    static float const angles[] = { (float)M_PI, 3.0f, -3.0f, 1.5f };
    FOR_LOOP(i, sizeof(angles) / sizeof(*angles)) {
        UnitData_t row;

        reset_entities(); setup_test_world();
        T_EQ(tr_ticks(tr_unit(&row, 1.1f, angles[i])), 1);
    }
    reset_entities(); setup_test_world();
}
#endif
