#ifdef BZ_TESTS
/*
 * t_creep_return_reaggro.c — a Neutral Hostile creep that is hit while it walks back to its guard spot.
 *
 * Units\MiscGame.txt sends a creep home after GuardReturnTime "without getting attacked by anyone" and "regardless
 * of who's attacking it" only beyond MaxGuardDistance (1000). The engine's returning creep ignored every hit until it
 * was home, so each leash gave the player free hits for the whole walk back. Covered: a returning creep 700 from its
 * anchor that is hit attacks its attacker; at 1100 it keeps walking home; an idle camp mate answers the hit at 700;
 * an enemy walking beside a returning creep without attacking it is ignored; a ranged unit just outside
 * MaxGuardDistance hitting the creep as it comes inside does not make it stutter at the leash edge.
 */
#include "test.h"
#include "../skills/attack_lost.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

#define CRR_ACQUIRE 200.0f // world units; the "Camp" range a melee map's script sets with SetUnitAcquireRange
#define CRR_RANGED 500.0f // world units; the archer's weapon range, which reaches the creep from where it stands
#define CRR_PLAYER 0u // player slot; the enemies' owner, an enemy of Neutral Hostile
#define CRR_HIT_MS 300u // ms; how often the oscillation case's archer hits, about a ranged unit's cooldown

/* An idle unit for `owner` at (x, y), driven by the scheduler, with one ground weapon of `range`, acquiring at
 * `acquire`. */
static edict_t *crr_unit(float x, float y, uint32_t owner, float range, float acquire) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, y);
    ent->s.player = owner;
    ent->svflags |= SVF_MONSTER;
    ent->movetype = MOVETYPE_STEP;
    ent->stand = unit_stand;
    ent->die = unit_die;
    ent->think = monster_think;
    ent->unitinfo.MoveSpeed = 300;
    ent->health.value = ent->health.max_value = 5000;
    ent->unit_state->attack1.type = ATK_NORMAL;
    ent->unit_state->attack1.range = range;
    ent->unit_state->attack1.cooldown = 1;
    ent->unit_state->attack1.damageBase = 1;
    ent->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND;
    ent->targtype = TARG_GROUND;
    ent->runtime.acquisition_range = acquire;
    unit_stand(ent);
    gi.LinkEntity(ent);
    return ent;
}

static void crr_world(void) {
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[CRR_PLAYER].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[PLAYER_NEUTRAL_AGGRESSIVE].playerType = kPlayerTypeNeutral;
}

/* An idle camp creep anchored at (anchor, 0), standing there. */
static edict_t *crr_creep(float anchor) {
    edict_t *creep = crr_unit(anchor, 0, PLAYER_NEUTRAL_AGGRESSIVE, 90.0f, CRR_ACQUIRE);
    G_CreepGuardInit(creep);
    return creep;
}

/* A creep anchored at the origin whose fight ended at x with nobody left: it is walking home. */
static edict_t *crr_returning(float x) {
    edict_t *creep = crr_creep(0);
    creep->s.origin2.x = creep->s.origin.x = x;
    gi.LinkEntity(creep);
    G_CreepGuardAutoCombat(creep);
    G_CreepGuardCombatEnd(creep);
    return creep;
}

static bool crr_attacks(edict_t const *unit, edict_t const *target) {
    return unit->goalentity == target && unit->currentmove && unit->currentmove->proc == CAbilityAttack;
}

static bool crr_walks_home(edict_t const *creep) {
    return creep->orders->creep_guard_phase == CREEP_GUARD_RETURNING && creep->currentmove &&
           creep->currentmove->proc == CAbilityMove;
}

static void crr_frame(void) {
    level.time += FRAMETIME;
    G_RunEntities();
}

static float crr_home(edict_t const *creep) {
    return Vector2_distance(&creep->s.origin2, &creep->orders->creep_guard_origin);
}

static void crr_done(void) { reset_entities(); setup_test_world(); }

/* Inside MaxGuardDistance a hit ends the walk home: leashed combat against the attacker, the leash timers new. */
TEST(wc3_creep_return_reaggro, hit_inside_max_guard_distance_turns_the_creep) {
    edict_t *creep, *archer;
    crr_world();
    creep = crr_returning(700);
    T_ASSERT(crr_walks_home(creep));
    archer = crr_unit(900, 0, CRR_PLAYER, CRR_RANGED, 0.0f);
    level.time += 6000; /* longer than GuardReturnTime since the creep was last hit */
    T_Damage(creep, archer, 1);
    T_ASSERT(crr_attacks(creep, archer));
    T_EQ(creep->orders->creep_guard_phase, CREEP_GUARD_COMBAT);
    T_EQ(creep->orders->creep_guard_last_hit_ms, level.time);
    T_EQ(creep->orders->creep_guard_outside_ms, 0u);
    FOR_LOOP(i, 1000 / FRAMETIME) crr_frame();
    T_ASSERT(crr_attacks(creep, archer));
    T_EQ(creep->orders->creep_guard_phase, CREEP_GUARD_COMBAT);
    crr_done();
}

/* Beyond MaxGuardDistance the creep goes home whoever hits it. */
TEST(wc3_creep_return_reaggro, hit_beyond_max_guard_distance_keeps_walking) {
    edict_t *creep, *archer;
    crr_world();
    creep = crr_returning(1100);
    archer = crr_unit(1300, 0, CRR_PLAYER, CRR_RANGED, 0.0f);
    T_Damage(creep, archer, 1);
    T_ASSERT(crr_walks_home(creep));
    T_ASSERT(creep->goalentity != archer);
    FOR_LOOP(i, 1000 / FRAMETIME) crr_frame();
    T_ASSERT(crr_walks_home(creep));
    T_ASSERT(crr_home(creep) < 1000.0f);
    crr_done();
}

/* The hit is a camp notice like any other: an idle mate within CreepCallForHelp (600) of the victim joins. */
TEST(wc3_creep_return_reaggro, idle_camp_mate_answers_the_hit) {
    edict_t *creep, *mate, *archer;
    crr_world();
    mate = crr_creep(200);
    creep = crr_returning(700);
    archer = crr_unit(900, 0, CRR_PLAYER, CRR_RANGED, 0.0f);
    T_ASSERT(!crr_attacks(mate, archer));
    T_Damage(creep, archer, 1);
    T_ASSERT(crr_attacks(creep, archer));
    T_ASSERT(crr_attacks(mate, archer));
    T_EQ(mate->orders->creep_guard_phase, CREEP_GUARD_COMBAT);
    crr_done();
}

/* Only an attack turns a returning creep: an enemy walking beside it all the way home is left alone. */
TEST(wc3_creep_return_reaggro, enemy_beside_a_returning_creep_is_ignored) {
    edict_t *creep, *walker;
    vec2_t const goal = { 100, 80 };
    crr_world();
    creep = crr_returning(700);
    walker = crr_unit(650, 80, CRR_PLAYER, 90.0f, 0.0f);
    order_move(walker, Waypoint_add(&goal));
    FOR_LOOP(i, 5000 / FRAMETIME) {
        if (creep->orders->creep_guard_phase != CREEP_GUARD_RETURNING) break;
        T_ASSERT(!crr_attacks(creep, walker));
        crr_frame();
    }
    T_EQ(creep->orders->creep_guard_phase, CREEP_GUARD_IDLE);
    T_ASSERT(crr_home(creep) < 100.0f);
    crr_done();
}

/* A ranged unit 1150 from the anchor shoots the creep as it comes inside MaxGuardDistance. Chasing it would cross
 * the hard leash again, so a creep that turned at each hit would stutter at the edge. It must turn at most once and
 * end either in reach of the archer or at home. */
TEST(wc3_creep_return_reaggro, ranged_attacker_outside_the_leash_does_not_stutter) {
    edict_t *creep, *archer;
    uint32_t turns = 0;
    bool reached, home;
    crr_world();
    creep = crr_returning(1050);
    archer = crr_unit(1150, 0, CRR_PLAYER, CRR_RANGED, 0.0f);
    FOR_LOOP(i, 8000 / FRAMETIME) {
        bool const was = creep->orders->creep_guard_phase == CREEP_GUARD_RETURNING;
        if ((i * FRAMETIME) % CRR_HIT_MS == 0 && Vector2_distance(&creep->s.origin2, &archer->s.origin2) <= CRR_RANGED)
            T_Damage(creep, archer, 1);
        crr_frame();
        turns += was && creep->orders->creep_guard_phase == CREEP_GUARD_COMBAT;
    }
    reached = crr_attacks(creep, archer) && S_AttackReaches(creep, archer);
    home = creep->orders->creep_guard_phase == CREEP_GUARD_IDLE && crr_home(creep) < 100.0f;
    T_ASSERT(turns <= 1);
    T_ASSERT(reached || home);
    crr_done();
}

#endif
