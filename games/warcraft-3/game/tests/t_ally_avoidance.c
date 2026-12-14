#ifdef BZ_TESTS
/*
 * t_ally_avoidance.c — a unit walking around friendly units picks one side.
 *
 * Footmen Frenzy spawns attack-move to the map's centre past their own army.
 * When allies stand in the way, the walker must pick a side and go around the
 * group, as retail 1.29.2 does, not swing its facing left and right each tick.
 *
 * Covered (real G_RunFrame scheduler, attack-move point order):
 *   - a line of idle allies across the walker's line: one side, no wiggle, gets past
 *   - the kept side boxed in: the walker takes the other side instead of standing
 *   - a deflection eases back one 15-degree ring a tick instead of swinging to the smallest free one
 *   - the kept side never steps straight back
 */

#include <math.h>
#include <string.h>
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

#define ALLY_RADIUS 16.0f // world units; Footman collision size, every unit here
#define ALLY_SPEED 270.0f // world units/s; Footman move speed
#define ALLY_TURN 0.6f // radians per 0.03 s movement update; Footman turnRate (the fixture row has none)
#define ALLY_LINE_X 160.0f // world units; where the line of standing allies stands across the walk
#define ALLY_LINE_COUNT 5 // units; touching shoulder to shoulder, 160 units wide
#define ALLY_GOAL_X 700.0f // world units; the attack-move point beyond the line
#define ALLY_RUN_TICKS 60 // ticks of 100 ms; ample for 700 units at 270/s plus the detour
#define ALLY_FLIP_DEG 5.0f // degrees; facing deflection below this counts as "on the line", not a side
#define ALLY_AHEAD (ALLY_RADIUS * 2.0f + 8.0f) // world units; an ally this far ahead blocks every step to 45 degrees

/* A Footman-sized unit of Player 1 the scheduler drives with the production callbacks. */
static edict_t *ally_unit(float x, float y) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, y);
    ent->svflags |= SVF_MONSTER;
    ent->movetype = MOVETYPE_STEP;
    ent->collision = ALLY_RADIUS;
    ent->unitinfo.MoveSpeed = ALLY_SPEED;
    ent->unitinfo.TurnSpeed = ALLY_TURN;
    ent->s.model = 1; /* IS_HOLLOW requires a model */
    ent->stand = unit_stand;
    ent->think = monster_think;
    ent->die = unit_die;
    gi.LinkEntity(ent);
    unit_stand(ent);
    return ent;
}

/* Which side of the goal line from `from` the direction `angle` points to: +1 left, -1 right, 0 within
 * ALLY_FLIP_DEG of it. */
static int ally_side(vec2_t const *from, float angle, vec2_t const *goal) {
    vec2_t const to = Vector2_sub(goal, from);
    float dev = angle - atan2f(to.y, to.x);
    while (dev > (float)M_PI) dev -= 2.0f * (float)M_PI;
    while (dev < -(float)M_PI) dev += 2.0f * (float)M_PI;
    return fabsf(dev) < DEG2RAD(ALLY_FLIP_DEG) ? 0 : dev > 0.0f ? 1 : -1;
}

/* Count a change between the two sides; ticks on the goal line (side 0) keep the last side. */
static void ally_count_flip(int side, int *last, int *flips) {
    if (side && *last && side != *last)
        (*flips)++;
    if (side)
        *last = side;
}

static void ally_run_frame(void) {
    level.started = level.scriptsStarted = true;
    level.time += FRAMETIME;
    globals.RunFrame();
}

/* An empty world with a script loaded, so the scheduler's JASS events run as in a game. */
static void ally_reset(void) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
}

/* Put a walker at the origin turned `facing` degrees to its left, attack-moving along +x, and run one tick. */
static edict_t *ally_first_step(float facing) {
    vec2_t const goal = { ALLY_GOAL_X, 0.0f };
    edict_t *walker = ally_unit(0.0f, 0.0f);
    walker->s.angle = DEG2RAD(facing);
    T_ASSERT(unit_issueorder(walker, "attack", &goal));
    /* These tests measure the slide fan of a walker already under way: the leg's first route, which goes round idle
     * bodies at once (#1307, t_u_pocket.c), is taken, and the next waits for a stall. */
    walker->movement->dynamic_retry_valid = true, walker->movement->dynamic_retry_time = level.time;
    ally_run_frame();
    return walker;
}

/* The player's report: friendly units stand between a spawn and the centre, and the spawn wiggles left and
 * right instead of walking around them. Five allies stand shoulder to shoulder across the line; the walker,
 * a little off the line's middle as a spawn rarely lines up exactly, attack-moves through. Its facing and
 * each tick's step may leave the goal line to one side and come back, but never swap sides while the
 * allies are still ahead, and it gets past them. */
TEST(wc3_ally_avoidance, walker_picks_one_side_around_standing_allies) {
    vec2_t const goal = { ALLY_GOAL_X, 0.0f };
    int face_last = 0, face_flips = 0, step_last = 0, step_flips = 0;

    ally_reset();
    FOR_LOOP(i, ALLY_LINE_COUNT)
        ally_unit(ALLY_LINE_X, ((float)i - (ALLY_LINE_COUNT - 1) * 0.5f) * ALLY_RADIUS * 2.0f);
    edict_t *walker = ally_unit(0.0f, 6.0f);
    T_ASSERT(unit_issueorder(walker, "attack", &goal));
    FOR_LOOP(t, ALLY_RUN_TICKS) {
        vec2_t const from = walker->s.origin2;
        ally_run_frame();
        if (walker->s.origin2.x > ALLY_LINE_X)
            break;
        vec2_t const step = Vector2_sub(&walker->s.origin2, &from);
        ally_count_flip(ally_side(&walker->s.origin2, walker->s.angle, &goal), &face_last, &face_flips);
        if (Vector2_len(&step) > 0.5f)
            ally_count_flip(ally_side(&from, atan2f(step.y, step.x), &goal), &step_last, &step_flips);
    }
    T_EQ(face_flips, 0);
    T_EQ(step_flips, 0);
    FOR_LOOP(t, ALLY_RUN_TICKS)
        ally_run_frame();
    T_ASSERT(walker->s.origin2.x > ALLY_LINE_X + ALLY_RADIUS * 2.0f);
}

/* The side a walker keeps is a preference, not a wall: turned to its left, with allies ahead, on its left
 * and behind it on that side, every left step through the half turn is blocked, so it takes the first free
 * step on the right (60 degrees) instead of standing still. */
TEST(wc3_ally_avoidance, walker_changes_side_when_its_side_is_boxed_in) {
    ally_reset();
    ally_unit(ALLY_AHEAD, 0.0f);
    ally_unit(0.0f, ALLY_RADIUS * 2.0f);
    ally_unit(-ALLY_AHEAD, 0.0f);
    edict_t *walker = ally_first_step(60.0f);
    T_FEQ(RAD2DEG(walker->movement->heading), -60.0f, 0.01f);
    T_ASSERT(walker->s.origin2.y < -ALLY_RADIUS);
}

/* Along a staggered column the smallest free deflection swung a walker between 60 and 120 degrees every
 * tick. Turned 90 degrees to its left with one ally ahead, where every step up to 45 degrees is blocked,
 * it eases back to 75 degrees, one ring nearer the goal, not straight down to 60; turned only 30 degrees,
 * the same ally sends it to the first free step, 60. */
TEST(wc3_ally_avoidance, walker_eases_back_toward_the_goal_one_ring_a_tick) {
    ally_reset();
    ally_unit(ALLY_AHEAD, 0.0f);
    T_FEQ(RAD2DEG(ally_first_step(90.0f)->movement->heading), 75.0f, 0.01f);
    ally_reset();
    ally_unit(ALLY_AHEAD, 0.0f);
    T_FEQ(RAD2DEG(ally_first_step(30.0f)->movement->heading), 60.0f, 0.01f);
}

/* Straight back undoes the last step, and from there the straight step is free again: a walker whose
 * facing lagged those 180-degree swings rocked back and forth for good. Boxed in on its left from 15 to
 * 165 degrees, with straight back free and 60 degrees to the right free, it takes the right. */
TEST(wc3_ally_avoidance, walker_never_backs_straight_up_on_its_side) {
    ally_reset();
    ally_unit(ALLY_AHEAD, 0.0f);
    ally_unit(0.0f, ALLY_RADIUS * 2.0f);
    ally_unit(-20.0f, 36.0f);
    T_FEQ(RAD2DEG(ally_first_step(60.0f)->movement->heading), -60.0f, 0.01f);
}

#endif
