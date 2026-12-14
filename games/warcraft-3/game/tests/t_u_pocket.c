#ifdef BZ_TESTS
/*
 * t_u_pocket.c — a walker inside a U of idle units routes out through the opening (#1307).
 *
 * tools/parity/probes/move-u-pocket.j: a Footman stands inside a U of paused Footmen that opens away from its
 * goal, a wall of 21 units 32 apart 100 ahead of it and `side` units down each end. 1.29.2's walker heads for the
 * opening from its first step and is past the wall 3.5 s after the order with 8 a side; it counts the idle units
 * as obstacles in its route. Here it slid along the wall and was still inside at 20 s.
 *
 * Covered (real G_RunFrame scheduler, move point order):
 *   - side 8: the first steps head away from the wall, and the walker is past it within retail's time
 *   - side 4: it goes round the U's end without standing there (#1828)
 *   - side 0 (a plain wall): it still goes round
 */

#include <math.h>
#include "t_utils.h"
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

#define UPK_RADIUS 31.0f // world units; Footman collision size in 1.29.2's data, every unit here: the wall's units overlap, as in the probe (16 left them apart and hid #1828)
#define UPK_SPEED 270.0f // world units/s; Footman move speed
#define UPK_TURN 0.6f // radians per 0.03 s movement update; Footman turnRate (the fixture row has none)
#define UPK_WALL 21 // units; the probe's wall, 32 apart, 640 wide
#define UPK_AHEAD 100.0f // world units; the wall's distance ahead of the walker
#define UPK_GOAL 2000.0f // world units; the move point straight ahead, beyond the wall
#define UPK_CELLS 160 // pathmap cells per side, 32 world units each; a 5120-wide flat map holds the goal

/* A Footman-sized unit of Player 1 the scheduler drives with the production callbacks. */
static edict_t *upk_unit(float x, float y) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, y);
    ent->svflags |= SVF_MONSTER;
    ent->movetype = MOVETYPE_STEP;
    ent->collision = UPK_RADIUS;
    ent->unitinfo.MoveSpeed = UPK_SPEED;
    ent->unitinfo.TurnSpeed = UPK_TURN;
    ent->s.model = 1; /* IS_HOLLOW requires a model */
    ent->stand = unit_stand;
    ent->think = monster_think;
    ent->die = unit_die;
    gi.LinkEntity(ent);
    unit_stand(ent);
    return ent;
}

static void upk_block(float x, float y) { G_PauseUnit(upk_unit(x, y), true); }

static void upk_run_frame(void) {
    level.started = level.scriptsStarted = true;
    level.time += FRAMETIME;
    globals.RunFrame();
}

/* The probe's scene with `side` paused units down each end; returns the walker, ordered to the goal. */
static edict_t *upk_scene(int side) {
    vec2_t const goal = { 0.0f, UPK_GOAL };
    static uint8_t cells[UPK_CELLS * UPK_CELLS];
    float const half = 16.0f * (UPK_WALL - 1);
    reset_entities();
    setup_test_world();
    CM_SetupTestPathmap(UPK_CELLS, UPK_CELLS, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {-UPK_CELLS * 16.0f, -UPK_CELLS * 16.0f}, .max = {UPK_CELLS * 16.0f, UPK_CELLS * 16.0f}));
    level.time = 1000;
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    FOR_LOOP(i, UPK_WALL)
        upk_block(-half + 32.0f * i, UPK_AHEAD);
    for (int i = 1; i <= side; i++)
        upk_block(-half, UPK_AHEAD - 32.0f * i), upk_block(half, UPK_AHEAD - 32.0f * i);
    edict_t *walker = upk_unit(0.0f, 0.0f);
    walker->facing = DEG2RAD(90.0f);
    T_ASSERT(unit_issueorder(walker, "move", &goal));
    return walker;
}

/* Ticks until the walker is 40 past the wall, as the probe counts it, or -1 within `limit` ticks. */
static int upk_ticks_past(edict_t *walker, int limit) {
    FOR_LOOP(t, limit) {
        upk_run_frame();
        if (walker->s.origin2.y > UPK_AHEAD + 40.0f)
            return t + 1;
    }
    return -1;
}

/* 1.29.2, side 8: at tick 15 of the probe, 0.5 s after the order, the walker stood at (74, -74), already on its way
 * round the east end; it was past the wall at 4.5 s, 3.5 s after the order. */
TEST(wc3_u_pocket, walker_leaves_a_deep_pocket_through_its_opening) {
    edict_t *walker = upk_scene(8);
    FOR_LOOP(t, 5)
        upk_run_frame();
    T_ASSERT(walker->s.origin2.y < -20.0f);
    int const ticks = upk_ticks_past(walker, 60);
    T_ASSERT(ticks > 0);
    T_ASSERT(ticks <= 35); /* 4.5 s at most, with the 5 ticks above */
}

/* 1.29.2, side 4: past the wall at 3.8 s, 2.8 s after the order. Open Work Work's walker reached the U's east end
 * and stood there for 2.4 s: each tick it stood at the end unit and asked for a path again (#1828). */
TEST(wc3_u_pocket, walker_rounds_a_shallow_pocket_without_standing_at_its_end) {
    edict_t *walker = upk_scene(4);
    int const ticks = upk_ticks_past(walker, 100);
    T_ASSERT(ticks > 0);
    T_ASSERT(ticks <= 30); /* 3.0 s at most */
}

/* A plain wall (side 0): 1.29.2 was past it at 2.8 s, 1.8 s after the order. */
TEST(wc3_u_pocket, walker_goes_round_a_plain_wall) {
    edict_t *walker = upk_scene(0);
    int const ticks = upk_ticks_past(walker, 60);
    T_ASSERT(ticks > 0);
    T_ASSERT(ticks <= 25);
}

#endif
