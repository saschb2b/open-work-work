#ifdef BZ_TESTS
#include "../g_local.h"
#include "t_utils.h"
#include "guard_terrain.h"

/* A clear lane with a standing enemy on the exact point of the Attack order. */
static edict_t *occupied_pair(uint32_t type, float distance, edict_t **foe) {
    reset_entities();
    setup_test_world();
    guard_terrain();
    gi.ClearWorld();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    level.started = level.scriptsStarted = true;
    edict_t *a = NULL;
    FOR_LOOP(i, 2) {
        ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
        edict_t *u = alloc_test_unit(type, i * distance, 0);
        u->svflags |= SVF_MONSTER;
        u->s.player = i;
        u->s.model = 1;
        u->targtype = TARG_GROUND;
        u->movetype = MOVETYPE_STEP;
        u->collision = 31;
        u->unitinfo.MoveSpeed = 270;
        u->unitinfo.TurnSpeed = 0.6f;
        u->stand = unit_stand;
        u->think = monster_think;
        u->die = unit_die;
        u->health.value = u->health.max_value = 1000;
        gi.LinkEntity(u);
        unit_stand(u);
        if (!i) a = u;
        else *foe = u;
    }
    return a;
}

static void occupied_tick(void) {
    level.time += FRAMETIME;
    globals.RunFrame();
    CM_ProcessPathJobs(65536);
}

TEST(wc3_attackmove_occupied, unarmed_walker_stops_beside_enemy) {
    edict_t *foe, *a = occupied_pair(MAKEFOURCC('h','f','o','o'), 200, &foe);
    vec2_t const goal = {200, 0};
    a->unit_state->weaps_on = WC3_WEAPS_ON_SET;
    T_ASSERT(unit_issuetargetorder(a, "attack", foe));
    FOR_LOOP(i, 8) occupied_tick(); /* first 100 ms tick after retail's 0.75 s sample */
    T_EQ(G_GetCurrentOrderId(a), 0u);
    T_NULL(a->orders->attackmove_waypoint);
    T_ASSERT(Vector2_distance(&a->s.origin2, &goal) <= 100);
    T_ASSERT(Vector2_distance(&a->s.origin2, &goal) >= a->collision + foe->collision);
    reset_entities();
}

/* attack-once.j, case 10: an armed Footman sent by "attackonce" to an invulnerable one 300 away stands 50 short of it with
 * no order left. "attack" is the same point order. He used to park there with the order still running. */
TEST(wc3_attackmove_occupied, armed_walker_stops_beside_an_invulnerable_enemy) {
    edict_t *foe, *a = occupied_pair(MAKEFOURCC('h','f','o','o'), 300, &foe);
    vec2_t const goal = {300, 0};
    a->unit_state->weaps_on = WC3_WEAPS_ON_SET | 1u;
    a->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 11,
        .numberOfDice = 1, .sidesPerDie = 2, .damagePoint = 0.5f, .cooldown = 1.35f, .range = 90,
        .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    G_SetUnitFlag(foe, UNIT_FLAG_INVULNERABLE, true);
    T_ASSERT(unit_issueorder(a, "attack", &goal));
    FOR_LOOP(i, 55) occupied_tick(); /* the probe's 5.8 s, less the order's own start */
    T_EQ(G_GetCurrentOrderId(a), 0u);
    T_FEQ(foe->health.value, foe->health.max_value, 0.001f);
    T_ASSERT(Vector2_distance(&a->s.origin2, &goal) <= 100);
    reset_entities();
}

/* The Paladin's 0.433 s damage point fits between half-second orders, but not between 0.3 s orders. */
static void occupied_repeat(unsigned every, bool hit) {
    edict_t *foe, *a = occupied_pair(MAKEFOURCC('H','p','a','l'), 500, &foe);
    a->runtime.acquisition_range = a->unitinfo.AcquireRange = 500;
    a->unitinfo.MoveSpeed = 290;
    a->unit_state->weaps_on = WC3_WEAPS_ON_SET | 1u;
    a->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .weapon = WPN_NORMAL, .damageBase = 24,
        .numberOfDice = 1, .sidesPerDie = 2, .damagePoint = 0.433f, .cooldown = 2.0f, .range = 100,
        .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    FOR_LOOP(i, 55) {
        if (i % every == 0) T_ASSERT(unit_issueorder(a, "attack", &foe->s.origin2));
        occupied_tick();
    }
    T_ASSERT((foe->health.value < foe->health.max_value) == hit);
    T_ASSERT(Vector2_distance(&a->s.origin2, &foe->s.origin2) > 120);
    reset_entities();
}

TEST(wc3_attackmove_occupied, hero_can_finish_a_swing_between_orders) { occupied_repeat(5, true); }
TEST(wc3_attackmove_occupied, shorter_orders_interrupt_the_swing) { occupied_repeat(3, false); }
#endif
