#ifdef BZ_TESTS
#include "t_utils.h"

/* #2180: a unit that must turn into its propulsion window moves only on the movement updates after the one that
 * brought it within. 1.29.2's Goblin Zeppelin (turnRate 0.5, propWin 61, speed 270), facing 270 and sent 90 degrees
 * off, had not moved 0.05 s after the order and had moved 5 by 0.1 s, then 13 every 0.05 s
 * (tools/parity/probes/zeppelin-load.j). The engine turned it within on the first tick and flew the whole tick's 27. */

#define TTM_SPEED 270.0f // world units a second; the Zeppelin's speed
#define TTM_TICK_STEP (TTM_SPEED * FRAMETIME / 1000.0f) // world units; a whole tick's flight, 27

static edict_t *ttm_unit(float facing_deg) {
    edict_t *u = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0.0f, 0.0f);
    u->s.player = 0, u->targtype = TARG_GROUND, u->svflags |= SVF_MONSTER, u->movetype = MOVETYPE_STEP;
    u->stand = unit_stand, u->think = monster_think, u->collision = 16.0f;
    u->unitinfo.MoveSpeed = TTM_SPEED, u->unitinfo.TurnSpeed = 0.5f, u->unitinfo.PropWindow = DEG2RAD(61.0f);
    u->facing = DEG2RAD(facing_deg);
    u->health.value = u->health.max_value = 100.0f;
    gi.LinkEntity(u);
    unit_stand(u);
    return u;
}

static void ttm_tick(void) { level.time += FRAMETIME; G_RunEntities(); }

TEST(wc3_turn_then_move, a_unit_turning_into_its_window_moves_only_after_the_turn) {
    vec2_t const point = { 600.0f, 0.0f };
    edict_t *u;
    float first;
    reset_entities();
    setup_test_world();
    u = ttm_unit(270.0f);
    T_ASSERT(G_IssueUnitPointOrder(u, "move", &point, false, 0, 0.0f));
    ttm_tick();
    first = Vector2_len(&u->s.origin2);
    T_ASSERT(first < TTM_TICK_STEP * 0.7f); /* two of the tick's 3 or 4 updates turned it, without moving */
    T_ASSERT(first > 0.0f);
    ttm_tick();
    T_FEQ(Vector2_len(&u->s.origin2) - first, TTM_TICK_STEP, 2.0f); /* then a whole tick's flight */
}

/* A unit already facing within its window moves the whole first tick. */
TEST(wc3_turn_then_move, a_unit_facing_its_way_moves_the_whole_tick) {
    vec2_t const point = { 600.0f, 0.0f };
    edict_t *u;
    reset_entities();
    setup_test_world();
    u = ttm_unit(10.0f);
    T_ASSERT(G_IssueUnitPointOrder(u, "move", &point, false, 0, 0.0f));
    ttm_tick();
    T_FEQ(Vector2_len(&u->s.origin2), TTM_TICK_STEP, 2.0f);
}
#endif
