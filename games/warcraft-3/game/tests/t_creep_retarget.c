#ifdef BZ_TESTS
/*
 * t_creep_retarget.c — a Neutral Hostile creep whose automatic target runs out of its reach.
 *
 * In retail, pulling a hurt unit back from a creep makes the creep take the next unit it can hit. The engine's creep
 * chased its first target for as long as the leash let it: retaliation never retargets a unit that is already
 * attacking, so one unit running circles near the camp held a melee creep while the rest of the army hit it.
 * Covered: the creep leaves a fleeing target for the footman attacking it; with nobody else it chases until the leash
 * sends it home; an explicit Attack order, a player's or a creep's, keeps its target.
 */
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

#define RT_ACQUIRE 200.0f // world units; the "Camp" range a melee map's script sets with SetUnitAcquireRange
#define RT_FLEE 300.0f // world units; how far ahead of its pursuer the fleeing unit is kept, beyond any reach here
#define RT_PLAYER 0u // player slot; the footmen's owner, an enemy of Neutral Hostile and of RT_OTHER
#define RT_OTHER 1u // player slot; a second human player, for the player-unit case

/* A footman-shaped unit for `owner` at x on the y=0 line, idle, one melee ground weapon, acquiring at `acquire`. */
static edict_t *rt_unit(float x, uint32_t owner, float acquire) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    ent->s.player = owner;
    ent->svflags |= SVF_MONSTER;
    ent->movetype = MOVETYPE_STEP;
    ent->stand = unit_stand;
    ent->die = unit_die;
    ent->think = monster_think;
    ent->unitinfo.MoveSpeed = 300;
    ent->health.value = ent->health.max_value = 5000;
    ent->unit_state->attack1.type = ATK_NORMAL;
    ent->unit_state->attack1.range = 90.0f;
    ent->unit_state->attack1.cooldown = 1;
    ent->unit_state->attack1.damageBase = 1;
    ent->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND;
    ent->targtype = TARG_GROUND;
    ent->runtime.acquisition_range = acquire;
    unit_stand(ent);
    gi.LinkEntity(ent);
    return ent;
}

static bool rt_attacks(edict_t const *unit, edict_t const *target) {
    return unit->goalentity == target && unit->currentmove && unit->currentmove->proc == CAbilityAttack;
}

/* One scheduler frame, with `runner` kept RT_FLEE ahead of `chaser`: it runs as fast as it is chased. */
static void rt_frame(edict_t *chaser, edict_t *runner) {
    runner->s.origin2.x = runner->s.origin.x = chaser->s.origin2.x + RT_FLEE;
    runner->s.origin2.y = runner->s.origin.y = chaser->s.origin2.y;
    gi.LinkEntity(runner);
    level.time += FRAMETIME;
    G_RunEntities();
}

static void rt_world(void) {
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[RT_PLAYER].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[RT_OTHER].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[PLAYER_NEUTRAL_AGGRESSIVE].playerType = kPlayerTypeNeutral;
}

/* A camp creep at its anchor (0, 0) that has acquired footman A at 150 through its own idle scan. A acquires
 * nothing itself, so it never turns into an attacker of the creep. */
static edict_t *rt_creep_on(edict_t **runner) {
    edict_t *creep;
    rt_world();
    creep = rt_unit(0, PLAYER_NEUTRAL_AGGRESSIVE, RT_ACQUIRE);
    G_CreepGuardInit(creep);
    *runner = rt_unit(150, RT_PLAYER, 0.0f);
    FOR_LOOP(i, 1000 / FRAMETIME) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
    return creep;
}

static void rt_done(void) { reset_entities(); setup_test_world(); }

TEST(wc3_creep_retarget, fleeing_target_gives_way_to_the_unit_attacking_the_creep) {
    edict_t *runner, *creep = rt_creep_on(&runner), *second;
    T_ASSERT(rt_attacks(creep, runner));
    T_EQ(creep->orders->creep_guard_phase, CREEP_GUARD_COMBAT);
    second = rt_unit(creep->s.origin2.x - 60.0f, RT_PLAYER, 0.0f);
    order_attack(second, creep);
    T_ASSERT(rt_attacks(second, creep));
    FOR_LOOP(i, 1000 / FRAMETIME) rt_frame(creep, runner);
    T_ASSERT(rt_attacks(creep, second));
    T_EQ(creep->orders->creep_guard_phase, CREEP_GUARD_COMBAT);
    rt_done();
}

/* Nobody else to take: the creep keeps chasing, and only the leash ([Misc] MaxGuardDistance) turns it around. */
TEST(wc3_creep_retarget, alone_the_fleeing_target_is_chased_until_the_leash) {
    edict_t *runner, *creep = rt_creep_on(&runner);
    uint32_t frames = 0;
    T_ASSERT(rt_attacks(creep, runner));
    while (creep->orders->creep_guard_phase == CREEP_GUARD_COMBAT && frames++ < 8000 / FRAMETIME) {
        T_ASSERT(rt_attacks(creep, runner));
        rt_frame(creep, runner);
    }
    T_EQ(creep->orders->creep_guard_phase, CREEP_GUARD_RETURNING);
    T_ASSERT(Vector2_distance(&creep->s.origin2, &creep->orders->creep_guard_origin) > game.constants.guardDistance);
    rt_done();
}

/* An explicit Attack keeps its target, out of reach or not: a player's footman and a creep a script ordered. */
TEST(wc3_creep_retarget, explicit_attack_order_keeps_its_target) {
    edict_t *runner, *creep, *unit, *second;
    rt_world();
    unit = rt_unit(0, RT_PLAYER, RT_ACQUIRE);
    runner = rt_unit(RT_FLEE, RT_OTHER, 0.0f);
    T_ASSERT(unit_issuetargetorder(unit, "attack", runner));
    second = rt_unit(-60.0f, RT_OTHER, 0.0f);
    order_attack(second, unit);
    FOR_LOOP(i, 1000 / FRAMETIME) rt_frame(unit, runner);
    T_ASSERT(rt_attacks(unit, runner));

    creep = rt_creep_on(&runner);
    T_ASSERT(unit_issuetargetorder(creep, "attack", runner));
    second = rt_unit(creep->s.origin2.x - 60.0f, RT_PLAYER, 0.0f);
    order_attack(second, creep);
    FOR_LOOP(i, 1000 / FRAMETIME) rt_frame(creep, runner);
    T_ASSERT(rt_attacks(creep, runner));
    rt_done();
}

#endif
