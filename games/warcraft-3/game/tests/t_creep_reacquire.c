#ifdef BZ_TESTS
/*
 * t_creep_reacquire.c — what a Neutral Hostile creep does when its automatic attack ends.
 *
 * Retail sends a creep home for distance and time only ([Misc] GuardDistance, MaxGuardDistance, GuardReturnTime).
 * The engine started the walk home at every kill or lost target, and a returning creep ignores enemies, so a camp
 * broke off and took free hits each time one of the player's units died. Covered: after a kill the creep takes the
 * next enemy inside its acquisition range, or one still attacking it or its camp from beyond that range; an idle
 * enemy beyond the range and an attacker of another camp are left alone and the creep returns as before; a target
 * lost without a kill takes the same path through the scheduler.
 */
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

#define RQ_ACQUIRE 200.0f // world units; the "Camp" range a melee map's script sets with SetUnitAcquireRange
#define RQ_FAR 550.0f // world units; 400 from the creep: beyond RQ_ACQUIRE, inside [Misc] CreepCallForHelp (600)
#define RQ_PLAYER 0u // player slot; the footmen's owner, an enemy of Neutral Hostile

/* A footman-shaped unit for `owner` at x on the y=0 line, standing idle with one ground weapon of `range`. */
static edict_t *rq_unit(float x, uint32_t owner, float range) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    ent->s.player = owner;
    ent->svflags |= SVF_MONSTER;
    ent->movetype = MOVETYPE_STEP;
    ent->stand = unit_stand;
    ent->die = unit_die;
    ent->unitinfo.MoveSpeed = 300;
    ent->health.value = ent->health.max_value = 500;
    ent->unit_state->attack1.type = ATK_NORMAL;
    ent->unit_state->attack1.range = range;
    ent->unit_state->attack1.cooldown = 1;
    ent->unit_state->attack1.damageBase = 10;
    ent->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND;
    ent->targtype = TARG_GROUND;
    ent->runtime.acquisition_range = RQ_ACQUIRE;
    unit_stand(ent);
    gi.LinkEntity(ent);
    return ent;
}

/* A camp creep whose guard anchor is `anchor` and which stands at x, driven by the real scheduler. */
static edict_t *rq_creep(float anchor, float x) {
    edict_t *creep = rq_unit(anchor, PLAYER_NEUTRAL_AGGRESSIVE, 90.0f);
    creep->think = monster_think;
    G_CreepGuardInit(creep);
    creep->s.origin2.x = creep->s.origin.x = x;
    gi.LinkEntity(creep);
    return creep;
}

/* The creep 150 from its anchor with footman A 50 away; one scheduler second lets its idle scan acquire A. */
typedef struct { edict_t *creep, *first; } reacquireFix_t;

static void rq_run_second(void) {
    FOR_LOOP(i, 1000 / FRAMETIME) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
}

static bool rq_attacks(edict_t const *unit, edict_t const *target) {
    return unit->goalentity == target && unit->currentmove && unit->currentmove->proc == CAbilityAttack;
}

static void rq_setup(reacquireFix_t *fix) {
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[RQ_PLAYER].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[PLAYER_NEUTRAL_AGGRESSIVE].playerType = kPlayerTypeNeutral;
    fix->creep = rq_creep(0, 150);
    fix->first = rq_unit(200, RQ_PLAYER, 30.0f);
    rq_run_second();
}

/* The production kill: the creep's hit takes the last of A's health, which ends the creep's attack order. */
static void rq_kill_first(reacquireFix_t *fix) {
    T_Damage(fix->first, fix->creep, (int)fix->first->health.value + 100);
}

static void rq_done(void) { reset_entities(); setup_test_world(); }

TEST(wc3_creep_reacquire, kill_takes_the_next_enemy_in_range) {
    reacquireFix_t fix;
    edict_t *second;
    rq_setup(&fix);
    second = rq_unit(230, RQ_PLAYER, 30.0f);
    T_ASSERT(rq_attacks(fix.creep, fix.first));
    T_EQ(fix.creep->orders->creep_guard_phase, CREEP_GUARD_COMBAT);
    rq_kill_first(&fix);
    T_ASSERT(M_IsDead(fix.first));
    T_ASSERT(rq_attacks(fix.creep, second));
    T_EQ(fix.creep->orders->creep_guard_phase, CREEP_GUARD_COMBAT);
    rq_done();
}

TEST(wc3_creep_reacquire, kill_with_no_enemy_left_returns_home) {
    reacquireFix_t fix;
    rq_setup(&fix);
    T_ASSERT(rq_attacks(fix.creep, fix.first));
    rq_kill_first(&fix);
    T_EQ(fix.creep->orders->creep_guard_phase, CREEP_GUARD_RETURNING);
    T_ASSERT(fix.creep->currentmove && fix.creep->currentmove->proc == CAbilityMove);
    rq_done();
}

/* A ranged enemy 400 away is outside the 200 the creep acquires at, but it is attacking the creep. */
TEST(wc3_creep_reacquire, kill_answers_an_attacker_beyond_acquisition_range) {
    reacquireFix_t fix;
    edict_t *archer;
    rq_setup(&fix);
    archer = rq_unit(RQ_FAR, RQ_PLAYER, 500.0f);
    order_attack(archer, fix.creep);
    T_ASSERT(rq_attacks(archer, fix.creep));
    rq_kill_first(&fix);
    T_ASSERT(rq_attacks(fix.creep, archer));
    T_EQ(fix.creep->orders->creep_guard_phase, CREEP_GUARD_COMBAT);
    rq_done();
}

/* The same enemy standing idle is nobody's attacker: the kill does not widen what the creep acquires. It holds
 * position, since an idle unit 350 from the dying footman now answers his call for help ([Misc] CallForHelp, 600)
 * and so becomes an attacker. */
TEST(wc3_creep_reacquire, kill_ignores_an_idle_enemy_beyond_acquisition_range) {
    reacquireFix_t fix;
    edict_t *archer;
    rq_setup(&fix);
    archer = rq_unit(RQ_FAR, RQ_PLAYER, 500.0f);
    T_ASSERT(S_HoldPosition(archer));
    rq_kill_first(&fix);
    T_ASSERT(!rq_attacks(fix.creep, archer));
    T_EQ(fix.creep->orders->creep_guard_phase, CREEP_GUARD_RETURNING);
    rq_done();
}

/* The camp is the call-for-help group: an attacker of a creep anchored nearby is answered, one of a camp 2000
 * away is not. */
TEST(wc3_creep_reacquire, kill_answers_an_attacker_of_its_own_camp_only) {
    reacquireFix_t fix;
    edict_t *mate, *stranger, *archer;
    rq_setup(&fix);
    mate = rq_creep(100, 100);
    stranger = rq_creep(2150, 2150);
    archer = rq_unit(RQ_FAR, RQ_PLAYER, 2000.0f);
    order_attack(archer, stranger);
    T_ASSERT(rq_attacks(archer, stranger));
    rq_kill_first(&fix);
    T_EQ(fix.creep->orders->creep_guard_phase, CREEP_GUARD_RETURNING);

    rq_setup(&fix);
    mate = rq_creep(100, 100);
    archer = rq_unit(RQ_FAR, RQ_PLAYER, 500.0f);
    order_attack(archer, mate);
    T_ASSERT(rq_attacks(archer, mate));
    rq_kill_first(&fix);
    T_ASSERT(rq_attacks(fix.creep, archer));
    T_EQ(fix.creep->orders->creep_guard_phase, CREEP_GUARD_COMBAT);
    rq_done();
}

/* A target lost without a kill (removed here; loaded into a transport or turned invisible in a game) ends the
 * attack through the attack move's own validity check, which the scheduler runs. */
TEST(wc3_creep_reacquire, lost_target_takes_the_next_enemy_through_the_scheduler) {
    reacquireFix_t fix;
    edict_t *second;
    rq_setup(&fix);
    second = rq_unit(230, RQ_PLAYER, 30.0f);
    T_ASSERT(rq_attacks(fix.creep, fix.first));
    G_FreeEdict(fix.first);
    rq_run_second();
    T_ASSERT(rq_attacks(fix.creep, second));
    T_EQ(fix.creep->orders->creep_guard_phase, CREEP_GUARD_COMBAT);
    rq_done();
}

#endif
