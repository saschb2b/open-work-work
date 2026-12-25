#ifdef BZ_TESTS

/* A unit of a computer player or of Neutral Hostile never used a spell that has no autocast: an enemy Mountain King
 * never threw Storm Bolt and a Granite Golem never hurled its boulder. 1.29.2's AI scripts only teach the spells
 * (human.ai's skill arrays) and creeps have no script at all, so the engine decides the cast. Each test puts a
 * caster into a fight through the ordinary thinkers (acquisition, the attack loop) and runs simulation frames: no
 * test calls the cast policy itself. What each spell waits for is in t_ai_notice.c. */

#include "t_utils.h"

#define CA(a, b, c, d) MAKEFOURCC(a, b, c, d)
#define CA_BOLT CA('A', 'H', 't', 'b')
#define CA_HURL CA('A', 'C', 't', 'b')
#define CA_BURN CA('A', 'E', 'm', 'b')
#define CA_STUN CA('B', 's', 't', 'u') // the engine's stun status; the rows' BuffID BPSE is its retail name
#define CA_BOT 2 // player slot; the computer player whose AI script runs
#define CA_FOE 1 // player slot; the human enemy of every caster
#define CA_MANA 500.0f // mana; every caster's pool, several casts of any fixture spell
#define CA_BOLT_COST 61.0f // mana; the fixture's Storm Bolt, not the stock 75, so no constant can pass for it
#define CA_HURL_COST 63.0f // mana; the fixture's Hurl Boulder, not the stock 75
#define CA_BURN_COST 47.0f // mana; the fixture's Mana Burn, not the stock 60
#define CA_BURNED 90.0f // mana; what the fixture's Mana Burn takes, not the stock 50
#define CA_LIFE 5000.0f // hit points; nothing dies of 10-damage attacks and 100-damage bolts while a test runs
#define CA_WAIT 24 // frames; eight 300 ms cast slots, and the bolt's flight over 90 units
#define CA_FIGHT 40 // frames; two full 1.5 s weapon cooldowns, so a caster that still attacks lands another hit
#define CA_SECOND 11 // frames; past the one second between two of a computer's spells, inside the 3 s hero stun

void G_RunEntities(void);
void CM_ProcessPathJobs(uint32_t work_budget);

/* The rows as 1.29.2's AbilityData.slk has them (target lists, cooldown, range, durations, BuffID), except the
 * costs and Mana Burn's amount. Invisibility names friends only and Anti-magic Shell names no relation at all: the
 * two shapes of a unit-target spell that is not for an enemy. */
static char const ca_abilities[] =
    "ID;PWXL;N;E\nB;X10;Y6;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Rng1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"Dur1\"\nC;X9;K\"HeroDur1\"\nC;X10;K\"BuffID1\"\n"
    "C;X1;Y2;K\"AHtb\"\nC;X2;K\"AHtb\"\nC;X3;K\"air,ground,debris,enemy,neutral,organic\"\n"
    "C;X4;K61\nC;X5;K9\nC;X6;K600\nC;X7;K100\nC;X8;K5\nC;X9;K3\nC;X10;K\"BPSE\"\n"
    "C;X1;Y3;K\"ACtb\"\nC;X2;K\"ACtb\"\nC;X3;K\"air,ground,organic,enemy,neutral\"\n"
    "C;X4;K63\nC;X5;K8\nC;X6;K800\nC;X7;K100\nC;X8;K2\nC;X9;K2\nC;X10;K\"BPSE\"\n"
    "C;X1;Y4;K\"AEmb\"\nC;X2;K\"AEmb\"\nC;X3;K\"air,ground,enemy,neutral\"\n"
    "C;X4;K47\nC;X5;K7\nC;X6;K300\nC;X7;K90\nC;X8;K0\nC;X9;K0\n"
    "C;X1;Y5;K\"Aivs\"\nC;X2;K\"Aivs\"\nC;X3;K\"air,ground,organic,friend,nonsapper,neutral\"\n"
    "C;X4;K50\nC;X5;K0\nC;X6;K300\nC;X7;K0\nC;X8;K120\nC;X9;K120\nC;X10;K\"Binv\"\n"
    "C;X1;Y6;K\"Aams\"\nC;X2;K\"Aams\"\nC;X3;K\"air,ground,vuln,invu\"\n"
    "C;X4;K50\nC;X5;K0\nC;X6;K500\nC;X7;K0\nC;X8;K90\nC;X9;K90\nC;X10;K\"Bams,Bam2\"\n"
    "E\n";

static UnitAbilities_t const ca_golem = { .abilList = "ACtb" }, ca_burner = { .abilList = "AEmb" };
static UnitAbilities_t const ca_helper = { .abilList = "Aivs,Aams" }, ca_immune = { .abilList = "Amim" };
static UnitWeapons_t const ca_weapons = { .attacksEnabled = 1 };
static UnitBalance_t const ca_hero = { .strength = 20, .agility = 10, .intelligence = 15 };

/* The swapped-in AbilityData and what it replaced. */
typedef struct { slkTestData_t *rows, *old; } caWorld_t;

/* Player CA_BOT is a computer, whose AI script runs when `script` is set; CA_FOE and player 0 are humans. */
static caWorld_t ca_begin(bool script) {
    caWorld_t w = { parse_slk_string(ca_abilities), NULL };
    mapInfo_t *info;
    reset_entities();
    setup_test_world();
    level.time = 1000;
    info = (mapInfo_t *)level.mapinfo;
    info->players[0].playerType = info->players[CA_FOE].playerType = kPlayerTypeHuman;
    info->players[CA_BOT].playerType = kPlayerTypeComputer;
    memset(level.alliances, 0, sizeof(level.alliances));
    w.old = G_SetSLKRows("AbilityData", w.rows);
    T_ASSERT(start_test_computer(CA_BOT));
    if (!script) G_BotStop(CA_BOT);
    return w;
}

static void ca_end(caWorld_t w) {
    G_BotStop(CA_BOT);
    G_SetSLKRows("AbilityData", w.old);
    free_slk_rows(w.rows);
}

/* A live ground unit on the ordinary thinker, with a melee attack when `armed`. */
static edict_t *ca_unit(uint32_t class_id, float x, uint32_t player, bool armed, UnitAbilities_t const *abilities) {
    edict_t *unit = alloc_test_unit(class_id, x, 0);
    unit->s.player = player;
    unit->svflags |= SVF_MONSTER;
    unit->stand = unit_stand; unit->die = unit_die; unit->think = monster_think;
    unit->movetype = MOVETYPE_STEP;
    unit->unitinfo.MoveSpeed = 270.0f;
    unit->collision = 16.0f;
    unit->targtype = TARG_GROUND;
    unit->health.value = unit->health.max_value = CA_LIFE;
    unit->mana.value = unit->mana.max_value = CA_MANA;
    unit->runtime.acquisition_range = 600.0f;
    if (abilities) unit->data.UnitAbilities = abilities;
    if (armed) unit->data.UnitWeapons = &ca_weapons;
    unit->unit_state->attack1 = MAKE(unitAttack_t, .type = armed ? ATK_NORMAL : ATK_NONE,
        .weapon = armed ? WPN_NORMAL : WPN_NONE, .damageBase = 10, .numberOfDice = 1, .sidesPerDie = 1,
        .cooldown = 1.5f, .damagePoint = 0.3f, .range = 100.0f, .targetsAllowed = WC3_TARGET_FLAG_GROUND);
    gi.LinkEntity(unit); /* acquisition finds units through the area grid */
    unit->stand(unit);
    return unit;
}

/* A Mountain King that has learned Storm Bolt, as human.ai's skill array teaches it at level 1. */
static edict_t *ca_king(uint32_t player) {
    edict_t *king = ca_unit(CA('H', 'm', 'k', 'g'), 0, player, true, NULL);
    king->data.UnitBalance = &ca_hero;
    unit_learnability(king, CA_BOLT);
    return king;
}

/* It strikes back: a spell at an enemy waits for a blow. */
static edict_t *ca_enemy_hero(void) {
    edict_t *hero = ca_unit(CA('H', 'p', 'a', 'l'), 90, CA_FOE, true, NULL);
    hero->data.UnitBalance = &ca_hero;
    return hero;
}

static void ca_run(uint32_t frames) {
    FOR_LOOP(i, frames) {
        level.time += FRAMETIME;
        level.framenum++;
        G_RunEntities();
        CM_ProcessPathJobs(65536);
    }
}

/* Runs until `unit` has hurt `target`, the proof that its attack is under way, and says whether it got there. */
static bool ca_first_hit(edict_t *unit, edict_t *target) {
    FOR_LOOP(i, CA_FIGHT) {
        if (target->health.value < target->health.max_value) break;
        ca_run(1);
    }
    return target->health.value < target->health.max_value && unit->goalentity == target &&
        unit->currentmove && unit->currentmove->proc == CAbilityAttack;
}

static bool ca_attacks(edict_t const *unit, edict_t const *target) {
    return unit->goalentity == target && unit->currentmove && unit->currentmove->proc == CAbilityAttack;
}

/* Runs until the bolt has landed and `target` is stunned, CA_WAIT frames at most, and says whether it got there. */
static bool ca_stunned(edict_t *target) {
    FOR_LOOP(i, CA_WAIT) {
        if (unit_findstatus(target, CA_STUN)) break;
        ca_run(1);
    }
    return unit_findstatus(target, CA_STUN) != NULL;
}

/* The computer's Mountain King, struck by an enemy hero, throws Storm Bolt at it: the mana is spent, the hero is
 * stunned, and the King goes on with the same attack. */
TEST(wc3_ai_cast, computer_mountain_king_throws_storm_bolt) {
    caWorld_t w = ca_begin(true);
    edict_t *king = ca_king(CA_BOT), *hero = ca_enemy_hero();
    float hits;

    T_ASSERT(ca_stunned(hero));
    T_FEQ(king->mana.value, CA_MANA - CA_BOLT_COST, 0.5f);
    T_ASSERT(!S_SpellCooldownReady(king, CA_BOLT));
    T_ASSERT(ca_attacks(king, hero));

    hits = hero->health.value;
    ca_run(CA_FIGHT);
    T_ASSERT(hero->health.value < hits);
    T_ASSERT(ca_attacks(king, hero));
    /* One bolt: the hero was stunned for the rest of the test's fight and the spell is on its 9 s cooldown. */
    T_FEQ(king->mana.value, CA_MANA - CA_BOLT_COST, 1.0f);
    ca_end(w);
}

/* #1125. The lone Rock Golem used to stun even an unarmed Footman at 5000 HP. In 1.29.2
 * it opens with melee and throws when a Footman in the measured life band strikes back. */
TEST(wc3_ai_cast, creep_golem_hurls_boulder_and_stays_in_combat) {
    caWorld_t w = ca_begin(false);
    edict_t *golem = ca_unit(CA('n', 'g', 's', 't'), 0, PLAYER_NEUTRAL_AGGRESSIVE, true, &ca_golem);
    edict_t *enemy = ca_unit(CA('h', 'f', 'o', 'o'), 90, CA_FOE, false, NULL);
    float hits;

    G_CreepGuardInit(golem);
    T_ASSERT(ca_first_hit(golem, enemy));
    T_ASSERT(!unit_findstatus(enemy, CA_STUN));
    T_FEQ(golem->mana.value, CA_MANA, 0.5f);
    enemy->health.value = enemy->health.max_value = 220;
    T_Damage(golem, enemy, 10);
    T_ASSERT(ca_stunned(enemy));
    T_FEQ(golem->mana.value, CA_MANA - CA_HURL_COST, 0.5f);
    T_EQ(golem->orders->creep_guard_phase, CREEP_GUARD_COMBAT);
    T_ASSERT(ca_attacks(golem, enemy));

    hits = enemy->health.value;
    ca_run(CA_FIGHT);
    T_ASSERT(enemy->health.value < hits);
    T_EQ(golem->orders->creep_guard_phase, CREEP_GUARD_COMBAT);
    ca_end(w);
}

/* The same King and the same golem in a human player's hands only attack: the cast is the player's to order. */
TEST(wc3_ai_cast, human_players_units_do_not_cast) {
    caWorld_t w = ca_begin(true);
    edict_t *king = ca_king(0), *golem = ca_unit(CA('n', 'g', 's', 't'), -60, 0, true, &ca_golem);
    edict_t *hero = ca_enemy_hero();

    T_ASSERT(ca_first_hit(king, hero));
    ca_run(CA_FIGHT);
    T_FEQ(king->mana.value, CA_MANA, 0.001f);
    T_FEQ(golem->mana.value, CA_MANA, 0.001f);
    T_NULL(unit_findstatus(hero, CA_STUN));
    ca_end(w);
}

/* So does one of a computer slot that no AI script runs for, a campaign's army or that of a custom map's triggers
 * (ai-spell-rules.j, whose computer has no script). It used to be left alone. */
TEST(wc3_ai_cast, computer_without_a_running_script_casts_too) {
    caWorld_t w = ca_begin(false);
    edict_t *king = ca_king(CA_BOT), *hero = ca_enemy_hero();

    T_NULL(level.bots[CA_BOT].vm);
    T_ASSERT(ca_stunned(hero));
    T_FEQ(king->mana.value, CA_MANA - CA_BOLT_COST, 0.5f);
    ca_end(w);
}

/* A Mirror Image of the computer's hero is a copy that only attacks: it carries the skills and casts none. */
TEST(wc3_ai_cast, an_illusion_does_not_cast) {
    caWorld_t w = ca_begin(true);
    edict_t *king = ca_king(CA_BOT), *hero = ca_enemy_hero();

    king->aiflags |= AI_ILLUSION;
    T_ASSERT(ca_first_hit(king, hero));
    ca_run(CA_FIGHT);
    T_FEQ(king->mana.value, CA_MANA, 0.001f);
    T_NULL(unit_findstatus(hero, CA_STUN));
    ca_end(w);
}

/* One mana short of the cost, the King only attacks; with the cost, he casts. */
TEST(wc3_ai_cast, no_cast_without_the_mana) {
    caWorld_t w = ca_begin(true);
    edict_t *king = ca_king(CA_BOT), *hero = ca_enemy_hero();

    king->mana.value = CA_BOLT_COST - 1.0f;
    king->mana.max_value = CA_BOLT_COST - 1.0f; /* no regeneration into the cost */
    T_ASSERT(ca_first_hit(king, hero));
    ca_run(CA_FIGHT);
    T_FEQ(king->mana.value, CA_BOLT_COST - 1.0f, 0.001f);
    T_NULL(unit_findstatus(hero, CA_STUN));

    king->mana.value = king->mana.max_value = CA_BOLT_COST;
    T_ASSERT(ca_stunned(hero));
    T_FEQ(king->mana.value, 0.0f, 0.5f);
    ca_end(w);
}

/* A magic-immune target is no target of the order, so nothing is spent on it. */
TEST(wc3_ai_cast, no_cast_on_a_magic_immune_target) {
    caWorld_t w = ca_begin(true);
    edict_t *king = ca_king(CA_BOT), *enemy = ca_enemy_hero();

    enemy->data.UnitAbilities = &ca_immune;
    T_ASSERT(S_UnitSpellImmune(enemy));
    T_ASSERT(ca_first_hit(king, enemy));
    ca_run(CA_FIGHT);
    T_FEQ(king->mana.value, CA_MANA, 0.001f);
    T_NULL(unit_findstatus(enemy, CA_STUN));
    T_ASSERT(ca_attacks(king, enemy));
    ca_end(w);
}

/* The bolt goes at the hero who strikes the King, not at the Footman he is attacking, whose life is not worth it, and the
 * King's attack stays on his own target. It used to go at that target or the nearest other enemy. */
TEST(wc3_ai_cast, the_bolt_is_for_the_one_who_strikes) {
    caWorld_t w = ca_begin(true);
    edict_t *king = ca_king(CA_BOT), *enemy = ca_unit(CA('h', 'f', 'o', 'o'), 90, CA_FOE, false, NULL);
    edict_t *next = ca_unit(CA('h', 'f', 'o', 'o'), 300, CA_FOE, false, NULL);
    edict_t *last = ca_unit(CA('H', 'p', 'a', 'l'), 500, CA_FOE, false, NULL); /* `near` and `far` are windef.h's */

    last->data.UnitBalance = &ca_hero;
    T_ASSERT(ca_first_hit(king, enemy));
    ca_run(CA_FIGHT);
    T_FEQ(king->mana.value, CA_MANA, 0.001f); /* nobody has struck him yet */
    T_Damage(king, last, 10);
    T_ASSERT(ca_stunned(last));
    T_FEQ(king->mana.value, CA_MANA - CA_BOLT_COST, 0.5f);
    T_NULL(unit_findstatus(next, CA_STUN));
    T_NULL(unit_findstatus(enemy, CA_STUN));
    T_ASSERT(ca_attacks(king, enemy));
    ca_end(w);
}

/* A spell a script gave the unit at run time is used like one from its unit type's list, and no longer once it
 * is taken away again. */
TEST(wc3_ai_cast, an_ability_added_at_run_time_is_cast_and_a_removed_one_is_not) {
    caWorld_t w = ca_begin(true);
    edict_t *unit = ca_unit(CA('h', 'f', 'o', 'o'), 0, CA_BOT, true, NULL), *enemy = ca_enemy_hero();

    T_ASSERT(G_ActorAddSkill(unit, CA_HURL));
    T_ASSERT(ca_stunned(enemy));
    T_FEQ(unit->mana.value, CA_MANA - CA_HURL_COST, 0.5f);

    T_ASSERT(G_ActorRemoveSkill(unit, CA_HURL));
    S_SpellEndCooldown(unit, CA_HURL);
    ca_run(CA_FIGHT); /* past the 2 s stun, so only the missing ability holds the next boulder back */
    T_NULL(unit_findstatus(enemy, CA_STUN));
    T_FEQ(unit->mana.value, CA_MANA - CA_HURL_COST, 0.5f);
    ca_end(w);
}

/* A unit already under the spell's buff is not cast on again: with the cooldown gone, the stunned hero is not
 * bolted a second time, and it is once the stun has ended. */
TEST(wc3_ai_cast, stunned_target_is_not_stunned_again) {
    caWorld_t w = ca_begin(true);
    edict_t *king = ca_king(CA_BOT), *hero = ca_enemy_hero();
    heroabilitystatus_t *stun;

    T_ASSERT(ca_stunned(hero));
    T_FEQ(king->mana.value, CA_MANA - CA_BOLT_COST, 0.5f);

    S_SpellEndCooldown(king, CA_BOLT);
    ca_run(CA_SECOND);
    T_NOT_NULL(unit_findstatus(hero, CA_STUN));
    T_Damage(king, hero, 10); /* a stunned one does not strike by himself */
    ca_run(1);
    T_FEQ(king->mana.value, CA_MANA - CA_BOLT_COST, 0.5f);

    stun = unit_findstatus(hero, CA_STUN);
    if (stun) unit_removestatus(hero, stun, STATUS_REMOVE_SCRIPT);
    S_SpellEndCooldown(king, CA_BOLT);
    ca_run(CA_WAIT);
    T_FEQ(king->mana.value, CA_MANA - 2.0f * CA_BOLT_COST, 1.0f);
    ca_end(w);
}

/* 1.29.2 refuses Mana Burn on a unit without mana ("Must target a unit with mana."): nothing is cast on one, and a
 * unit with mana is burned for the row's amount. */
TEST(wc3_ai_cast, mana_burn_only_on_a_unit_with_mana) {
    caWorld_t w = ca_begin(true);
    edict_t *burner = ca_unit(CA('h', 'f', 'o', 'o'), 0, CA_BOT, true, &ca_burner);
    edict_t *enemy = ca_unit(CA('h', 'f', 'o', 'o'), 90, CA_FOE, true, NULL);

    enemy->mana.value = enemy->mana.max_value = 0.0f;
    T_ASSERT(!S_CastUnitTargetSpell(burner, CA_BURN, enemy));
    T_ASSERT(ca_first_hit(burner, enemy));
    ca_run(CA_FIGHT);
    T_FEQ(burner->mana.value, CA_MANA, 0.001f);

    enemy->mana.value = enemy->mana.max_value = 300.0f;
    ca_run(CA_WAIT);
    T_FEQ(burner->mana.value, CA_MANA - CA_BURN_COST, 0.5f);
    T_FEQ(enemy->mana.value, 300.0f - CA_BURNED, 0.5f);
    T_ASSERT(ca_attacks(burner, enemy));
    ca_end(w);
}

/* A spell for friends and a spell whose target list names no side are not this class's: the enemy in the fight
 * is made neither invisible nor magic-proof. Anti-magic Shell is a buff for the caster's side
 * (t_ai_cast_support.c): it goes on the fighting caster itself, once, and Invisibility on nobody. */
TEST(wc3_ai_cast, spells_not_meant_for_an_enemy_are_left_alone) {
    caWorld_t w = ca_begin(true);
    edict_t *caster = ca_unit(CA('h', 'f', 'o', 'o'), 0, CA_BOT, true, &ca_helper);
    edict_t *enemy = ca_unit(CA('h', 'f', 'o', 'o'), 90, CA_FOE, false, NULL);

    T_ASSERT(ca_first_hit(caster, enemy));
    ca_run(CA_FIGHT);
    T_FEQ(caster->mana.value, CA_MANA - 50.0f, 0.5f);
    T_NOT_NULL(unit_findstatus(caster, CA('B', 'a', 'm', 's')));
    T_NULL(unit_findstatus(caster, CA('B', 'i', 'n', 'v')));
    T_NULL(unit_findstatus(enemy, CA('B', 'i', 'n', 'v')));
    T_NULL(unit_findstatus(enemy, CA('B', 'a', 'm', 's')));
    ca_end(w);
}

#endif
