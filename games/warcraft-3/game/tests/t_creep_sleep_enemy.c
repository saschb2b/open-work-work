#ifdef BZ_TESTS
/* #1328. A Neutral Hostile creep made at night falls asleep only when no enemy is in its acquisition range.
 * Measured in 1.29.2 (tools/parity/probes/creep-sleep-enemy.j, docs/games/warcraft-3/creep-sleep.md): a Forest Troll
 * Berserker made by CreateUnit at midnight beside a paused Peasant 140 or 450 away stays awake, hits it at 0.9 s and
 * falls asleep 0.2 s after the kill; with the Peasant 600 away, or none, it is asleep at once. Here it fell asleep
 * on its first idle think whatever stood beside it. */
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

#define CSE_ACQUIRE 500.0f // world units; the troll's acquisition range (nftb acquire)

/* The troll's ranged attack, acquisition and natural sleep, which the fixture's Footman row lacks. */
static void cse_arm(edict_t *u) {
    u->unit_state->attack1.type = ATK_NORMAL;
    u->unit_state->attack1.range = 500;
    u->unit_state->attack1.cooldown = 1;
    u->unit_state->attack1.damageBase = 10;
    u->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND;
    u->runtime.acquisition_range = CSE_ACQUIRE;
    ((sleep_t *)G_AddSleep(u))->can_sleep = true;
}

/* A unit of `owner` at (x, 0); a creep gets a ranged attack, natural sleep and its first idle think. */
static edict_t *cse_unit(float x, uint32_t owner) {
    edict_t *u = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    u->s.player = owner;
    u->svflags |= SVF_MONSTER;
    u->movetype = MOVETYPE_STEP;
    u->stand = unit_stand;
    u->die = unit_die;
    u->collision = 16;
    u->targtype = TARG_GROUND;
    u->health.value = u->health.max_value = 220;
    unit_stand(u);
    gi.LinkEntity(u);
    if (owner == PLAYER_NEUTRAL_AGGRESSIVE) {
        cse_arm(u);
        u->think = monster_think;
        ai_stand(u);
    } else {
        G_PauseUnit(u, true);
    }
    return u;
}

/* Midnight on an empty map; returns the creep, made after a paused Peasant `gap` east of it (0: no Peasant). */
static edict_t *cse_scene(float gap, edict_t **prey) {
    reset_entities();
    setup_test_world();
    level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[PLAYER_NEUTRAL_AGGRESSIVE].playerType = kPlayerTypeNeutral;
    game.clients[PLAYER_NEUTRAL_AGGRESSIVE].jass.no_creep_sleep = 0;
    G_SetTimeOfDay(0.0f);
    G_UpdateTimeOfDay();
    *prey = gap > 0.0f ? cse_unit(gap, 0) : NULL;
    return cse_unit(0, PLAYER_NEUTRAL_AGGRESSIVE);
}

static void cse_run(int ms) {
    FOR_LOOP(i, ms / FRAMETIME) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
}

static void cse_restore(void) {
    G_SetTimeOfDay(12.0f);
    G_UpdateTimeOfDay();
    reset_entities();
    setup_test_world();
}

/* 1.29.2: the Peasant 140 and 450 away kept the troll awake, and it attacked. */
TEST(wc3_creep_sleep_enemy, an_enemy_in_acquisition_range_keeps_a_new_creep_awake) {
    edict_t *prey;
    edict_t *creep = cse_scene(140, &prey);
    cse_run(2000);
    T_ASSERT(!G_UnitIsSleeping(creep));
    T_ASSERT(creep->goalentity == prey);
    creep = cse_scene(450, &prey);
    cse_run(2000);
    T_ASSERT(!G_UnitIsSleeping(creep));
    T_ASSERT(creep->goalentity == prey);
    cse_restore();
}

/* 1.29.2: with the Peasant 600 away, beyond the 500 of acquisition, or with none, the troll was asleep at once. */
TEST(wc3_creep_sleep_enemy, a_new_creep_with_no_enemy_in_range_falls_asleep) {
    edict_t *prey;
    edict_t *creep = cse_scene(600, &prey);
    T_ASSERT(G_UnitIsSleeping(creep));
    creep = cse_scene(0, &prey);
    T_ASSERT(G_UnitIsSleeping(creep));
    cse_restore();
}

/* 1.29.2: the troll fell asleep 0.2 s after its Peasant died. */
TEST(wc3_creep_sleep_enemy, the_creep_falls_asleep_once_its_enemy_is_dead) {
    edict_t *prey;
    edict_t *creep = cse_scene(140, &prey);
    cse_run(500);
    T_ASSERT(!G_UnitIsSleeping(creep));
    prey->health.value = 1;
    T_Damage(prey, creep, 50);
    T_ASSERT(M_IsDead(prey));
    cse_run(1000);
    T_ASSERT(G_UnitIsSleeping(creep));
    cse_restore();
}
#endif
