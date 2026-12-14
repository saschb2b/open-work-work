#ifdef BZ_TESTS
/*
 * t_ally_call_for_help.c — who answers a call for help, as measured in 1.29.2.
 *
 * A scripted retail map had an enemy Rifleman shoot a held Footman of player 0 and logged each idle unit standing 400
 * and 700 from the victim (guard-position.md, call for help). Within the 600 CallForHelp radius: a Footman of an allied
 * player answered when the alliances carried ALLIANCE_HELP_REQUEST (victim's owner to ally) and ALLIANCE_HELP_RESPONSE
 * (ally to victim's owner), as SetPlayerAllianceStateBJ's allied states set them, with or without shared control, and
 * stayed when the alliance was passive alone; an idle Peasant stayed; a Footman whose acquisition range a script set
 * to 0 answered. The engine called the victim's own units only, the idle Peasant answered, and the passive Footman
 * stayed. Covered: those cases, and a unit a script classified UNIT_TYPE_PEON staying as the Peasant does.
 */
#include "test.h"
#include "../skills/s_skills.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

#define ACF_ACQUIRE 500.0f // world units; the Footman's acquire cell in UnitWeapons.slk
#define ACF_VICTIM 100.0f // world x; the Footman that is hit
#define ACF_NEAR 400.0f // world x; 300 from the victim, inside [Misc] CallForHelp (600)
#define ACF_ENEMY 1100.0f // world x; 1000 from the victim and 700 from ACF_NEAR, beyond ACF_ACQUIRE of both
#define ACF_REACH 1150.0f // world units; the attacker's range, enough to hit the victim from ACF_ENEMY
#define ACF_OWNER 0u // player slot; the victim's owner
#define ACF_FOE 1u // player slot; the attacker's owner, at war with everyone
#define ACF_ALLY 2u // player slot; allied with ACF_OWNER

/* A unit of `owner` at x on the y=0 line with one ground weapon of `range`, standing idle under the scheduler. */
static edict_t *acf_unit(uint32_t class_id, float x, uint32_t owner, float range) {
    edict_t *ent = alloc_test_unit(class_id, x, 0);
    ent->s.player = owner;
    ent->svflags |= SVF_MONSTER;
    ent->movetype = MOVETYPE_STEP;
    ent->stand = unit_stand;
    ent->die = unit_die;
    ent->think = monster_think;
    ent->unitinfo.MoveSpeed = 300;
    ent->health.value = ent->health.max_value = 500;
    ent->unit_state->attack1 = MAKE(unitAttack_t, .type = ATK_NORMAL, .range = range, .cooldown = 1, .damageBase = 10, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    ent->targtype = TARG_GROUND;
    ent->runtime.acquisition_range = ACF_ACQUIRE;
    unit_stand(ent);
    gi.LinkEntity(ent);
    return ent;
}

/* The victim and the enemy that hits it from beyond everyone's acquisition range; the ally's alliance flags both
 * ways are the test's. */
typedef struct { edict_t *victim, *enemy; } acfFix_t;

static void acf_setup(acfFix_t *fix, uint32_t to_ally, uint32_t from_ally) {
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    FOR_LOOP(i, 3) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    level.alliances[ACF_OWNER][ACF_ALLY] = to_ally;
    level.alliances[ACF_ALLY][ACF_OWNER] = from_ally;
    fix->victim = acf_unit(MAKEFOURCC('h','f','o','o'), ACF_VICTIM, ACF_OWNER, 30.0f);
    fix->enemy = acf_unit(MAKEFOURCC('h','f','o','o'), ACF_ENEMY, ACF_FOE, ACF_REACH);
}

static void acf_done(void) { reset_entities(); setup_test_world(); }

static bool acf_attacks(edict_t const *unit, edict_t const *target) {
    return unit->goalentity == target && unit->currentmove && unit->currentmove->proc == CAbilityAttack;
}

#define ACF_PASSIVE (1u << ALLIANCE_PASSIVE) // alliance bits; a passive alliance with no help flags
#define ACF_REQUEST (ACF_PASSIVE | (1u << ALLIANCE_HELP_REQUEST)) // the victim's owner asks the ally for help
#define ACF_RESPONSE (ACF_PASSIVE | (1u << ALLIANCE_HELP_RESPONSE)) // the ally answers the victim's owner

/* A full alliance, as SetPlayerAllianceStateBJ's allied states set it: the ally's idle Footman answers. */
TEST(wc3_ally_call_for_help, an_ally_that_answers_help_requests_answers) {
    acfFix_t fix;
    edict_t *ally;

    acf_setup(&fix, ACF_REQUEST, ACF_RESPONSE);
    ally = acf_unit(MAKEFOURCC('h','f','o','o'), ACF_NEAR, ACF_ALLY, 30.0f);
    T_Damage(fix.victim, fix.enemy, 10);
    T_ASSERT(acf_attacks(ally, fix.enemy));
    acf_done();
}

/* A passive alliance alone, or one missing either flag, calls no ally. */
TEST(wc3_ally_call_for_help, an_ally_without_both_help_flags_stays) {
    static struct { uint32_t to_ally, from_ally; } const cases[] = {
        { ACF_PASSIVE, ACF_PASSIVE },
        { ACF_REQUEST, ACF_PASSIVE },
        { ACF_PASSIVE, ACF_RESPONSE },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        acfFix_t fix;
        edict_t *ally;

        acf_setup(&fix, cases[i].to_ally, cases[i].from_ally);
        ally = acf_unit(MAKEFOURCC('h','f','o','o'), ACF_NEAR, ACF_ALLY, 30.0f);
        T_Damage(fix.victim, fix.enemy, 10);
        T_ASSERT(!acf_attacks(ally, fix.enemy));
        T_ASSERT(ally->currentmove->think == ai_stand);
        acf_done();
    }
}

/* An idle Peasant (UnitBalance type "peon", as 1.29.2's row) and a Footman a script made UNIT_TYPE_PEON stay. */
TEST(wc3_ally_call_for_help, an_idle_worker_stays) {
    acfFix_t fix;
    UnitBalance_t row;
    edict_t *peasant, *made;

    acf_setup(&fix, 0, 0);
    peasant = acf_unit(MAKEFOURCC('h','p','e','a'), ACF_NEAR, ACF_OWNER, 30.0f);
    row = *peasant->data.UnitBalance;
    row.type = "peon";
    peasant->data.UnitBalance = &row;
    made = acf_unit(MAKEFOURCC('h','f','o','o'), ACF_NEAR - 100.0f, ACF_OWNER, 30.0f);
    made->script_unit_types |= 1u << WC3_UNIT_TYPE_PEON;
    T_Damage(fix.victim, fix.enemy, 10);
    T_ASSERT(!acf_attacks(peasant, fix.enemy));
    T_ASSERT(!acf_attacks(made, fix.enemy));
    T_ASSERT(peasant->currentmove->think == ai_stand);
    acf_done();
}

/* An acquisition range of 0 (an authored acquire of 0; a script's SetUnitAcquireRange of 0 is refused, #1740) keeps a
 * unit from acquiring by itself, not from answering a call. */
TEST(wc3_ally_call_for_help, a_unit_with_no_acquisition_range_answers) {
    acfFix_t fix;
    edict_t *mate;

    acf_setup(&fix, 0, 0);
    mate = acf_unit(MAKEFOURCC('h','f','o','o'), ACF_NEAR, ACF_OWNER, 30.0f);
    mate->runtime.acquisition_range = 0.0f;
    T_Damage(fix.victim, fix.enemy, 10);
    T_ASSERT(acf_attacks(mate, fix.enemy));
    acf_done();
}
#endif
