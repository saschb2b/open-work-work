/*
 * t_passive_only_targets.c - whom the words enemy, friend, ally and neutral of a target list mean when a player's
 * alliances differ (#2931). 1.29.2 reads what the caster's player gives the target's owner: nothing passive is an
 * enemy, ALLIANCE_PASSIVE with ALLIANCE_SHARED_SPELLS a friend, ALLIANCE_PASSIVE without it neutral, as Neutral Passive
 * is (tools/parity/probes/alliance-words.j, alliance-spells.j). Ours took every passive player for a friend, so
 * Storm Bolt was refused and Healing Wave taken. docs/games/warcraft-3/spell-target-refusals.md
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define POT_BOLT MAKEFOURCC('A','H','t','b') // rawcode; Storm Bolt, enemies and neutral
#define POT_SLOW MAKEFOURCC('A','s','l','o') // rawcode; Slow, enemies alone
#define POT_FIRE MAKEFOURCC('A','i','n','f') // rawcode; Inner Fire, friends and neutral
#define POT_WAVE MAKEFOURCC('A','O','h','w') // rawcode; Healing Wave, friends alone
#define POT_HOLY MAKEFOURCC('A','H','h','b') // rawcode; Holy Light, names no side
#define POT_CLAP MAKEFOURCC('A','H','t','c') // rawcode; Thunder Clap, names `neutral` and no enemies
#define POT_PASSIVE (1u << ALLIANCE_PASSIVE) // alliance bits; a player who is only passive
#define POT_ALLY (POT_PASSIVE | 1u << ALLIANCE_SHARED_SPELLS) // alliance bits; what makes a friend of it
#define POT_OTHERS (1u << ALLIANCE_SHARED_VISION | 1u << ALLIANCE_SHARED_CONTROL | 1u << ALLIANCE_HELP_REQUEST | \
                    1u << ALLIANCE_HELP_RESPONSE | 1u << ALLIANCE_SHARED_XP) // alliance bits; none of them counts

/* Stock targs of the six. */
static char const pot_abilities[] =
    "ID;PWXL;N;EBB;Y7;X10\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"Cost1\"\n"
    "C;Y1;X6;K\"Cool1\"\nC;Y1;X7;K\"Rng1\"\nC;Y1;X8;K\"Dur1\"\nC;Y1;X9;K\"DataA1\"\nC;Y1;X10;K\"Area1\"\n"
    "C;Y2;X1;K\"AHtb\"\nC;X2;K\"AHtb\"\nC;X3;K1\nC;X4;K\"ground,air,neutral,enemy\"\nC;X7;K600\nC;X8;K5\nC;X9;K100\n"
    "C;Y3;X1;K\"Aslo\"\nC;X2;K\"Aslo\"\nC;X3;K1\nC;X4;K\"air,ground,enemy\"\nC;X7;K600\nC;X8;K5\n"
    "C;Y4;X1;K\"Ainf\"\nC;X2;K\"Ainf\"\nC;X3;K1\nC;X4;K\"air,ground,friend,self,neutral\"\nC;X7;K600\nC;X8;K5\n"
    "C;Y5;X1;K\"AOhw\"\nC;X2;K\"AOhw\"\nC;X3;K1\nC;X4;K\"ground,air,friend,vuln,invu,self\"\nC;X7;K700\nC;X9;K100\n"
    "C;Y6;X1;K\"AHhb\"\nC;X2;K\"AHhb\"\nC;X3;K1\nC;X4;K\"air,ground,organic\"\nC;X7;K800\nC;X9;K200\n"
    "C;Y7;X1;K\"AHtc\"\nC;X2;K\"AHtc\"\nC;X3;K1\nC;X4;K\"ground,neutral,organic\"\nC;X8;K5\nC;X9;K60\nC;X10;K400\nE\n";
static char const pot_profile[] = "[AHtb]\nOrder=thunderbolt\n[Aslo]\nOrder=slow\n[Ainf]\nOrder=innerfire\n"
    "[AOhw]\nOrder=healingwave\n[AHhb]\nOrder=holybolt\n[AHtc]\nOrder=thunderclap\n";
static UnitAbilities_t const pot_caster = { .abilList = "AHtb,Aslo,Ainf,AOhw,AHhb,AHtc" };
static UnitData_t const pot_foot = { .moveTypeName = "foot" };

typedef struct { slkTestData_t *rows, *old; edict_t *caster, *target; uint32_t given; } potFix_t;

/* Player 0's caster and a wounded Footman of `owner` 200 east, whom player 0 gives `alliances`. */
static void pot_begin(potFix_t *fix, uint32_t owner, uint32_t alliances) {
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    fix->given = level.alliances[0][owner];
    if (owner) level.alliances[0][owner] = alliances;
    fix->rows = parse_slk_string(pot_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    T_ASSERT(G_TestPushAbilityConfig(pot_profile));
    fix->caster = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 0, 0);
    fix->caster->s.player = 0; fix->caster->svflags |= SVF_MONSTER; fix->caster->targtype = TARG_GROUND;
    fix->caster->stand = unit_stand; fix->caster->think = monster_think; fix->caster->movetype = MOVETYPE_STEP;
    fix->caster->data.UnitAbilities = &pot_caster;
    fix->caster->mana.value = fix->caster->mana.max_value = 500;
    /* A Hero has five ranks; Thunder Clap comes from the unit's abilList alone. */
    uint32_t const codes[MAX_HERO_ABILITIES] = { POT_BOLT, POT_SLOW, POT_FIRE, POT_WAVE, POT_HOLY };
    FOR_LOOP(i, MAX_HERO_ABILITIES) fix->caster->unit_state->ranks[i] = MAKE(heroability_t, .code = codes[i], .level = 1);
    gi.LinkEntity(fix->caster); fix->caster->stand(fix->caster);
    fix->target = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 200, 0);
    fix->target->s.player = owner; fix->target->svflags |= SVF_MONSTER;
    fix->target->targtype = TARG_GROUND; fix->target->data.UnitData = &pot_foot;
    fix->target->health.value = 200; fix->target->health.max_value = 420;
    gi.LinkEntity(fix->target);
}

static void pot_end(potFix_t *fix, uint32_t owner) {
    level.alliances[0][owner] = fix->given;
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", fix->old); free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

/* Which of the five orders the Footman takes: the bits bolt 1, slow 2, inner fire 4, healing wave 8, holy light 16. */
static uint32_t pot_orders(uint32_t owner, uint32_t alliances) {
    static cstring_t const orders[] = { "thunderbolt", "slow", "innerfire", "healingwave", "holybolt" };
    uint32_t taken = 0;
    FOR_LOOP(i, 5) {
        potFix_t fix;
        pot_begin(&fix, owner, alliances);
        if (G_IssueUnitTargetOrder(fix.caster, orders[i], fix.target, false, 0)) taken |= 1u << i;
        pot_end(&fix, owner);
    }
    return taken;
}

/* The order row of alliance-words.j for a player who is only passive: Storm Bolt, Inner Fire and Holy Light. */
TEST(wc3_passive_only_targets, a_player_only_passive_is_neutral) {
    T_EQ(pot_orders(1, POT_PASSIVE), 1 | 4 | 16);
    T_EQ(pot_orders(1, POT_PASSIVE | POT_OTHERS), 1 | 4 | 16);
}

/* Neutral Passive answers the same three. */
TEST(wc3_passive_only_targets, neutral_passive_answers_the_same) {
    T_EQ(pot_orders(PLAYER_NEUTRAL_PASSIVE, POT_PASSIVE), 1 | 4 | 16);
}

/* With shared spells the player is a friend: Inner Fire, Healing Wave and Holy Light, as for a unit of one's own. */
TEST(wc3_passive_only_targets, shared_spells_make_a_friend) {
    T_EQ(pot_orders(1, POT_ALLY), 4 | 8 | 16);
    T_EQ(pot_orders(0, 0), 4 | 8 | 16);
}

/* Without ALLIANCE_PASSIVE nothing else shared helps: an enemy, for Storm Bolt and Slow. */
TEST(wc3_passive_only_targets, without_passive_it_is_an_enemy) {
    T_EQ(pot_orders(1, 0), 1 | 2);
    T_EQ(pot_orders(1, 1u << ALLIANCE_SHARED_SPELLS | POT_OTHERS), 1 | 2);
}

/* Only what the caster's player gives counts, not what the owner gives back. */
TEST(wc3_passive_only_targets, the_owners_own_flags_do_not_count) {
    uint32_t const back = level.alliances[1][0];
    level.alliances[1][0] = POT_ALLY;
    T_EQ(pot_orders(1, POT_PASSIVE), 1 | 4 | 16);
    T_EQ(pot_orders(1, 0), 1 | 2);
    level.alliances[1][0] = back;
}

/* The splash lists of attacks read the same words, and IsUnitAlly and the attack order keep to ALLIANCE_PASSIVE. */
TEST(wc3_passive_only_targets, splash_lists_read_the_same_words) {
    potFix_t fix;
    uint32_t const ground = G_TargetFlagForType(TARG_GROUND);
    pot_begin(&fix, 1, POT_PASSIVE);
    T_ASSERT(S_AttackAreaAllows(fix.caster, fix.target, ground | WC3_SPLASH_FLAG_NEUTRAL));
    T_ASSERT(!S_AttackAreaAllows(fix.caster, fix.target, ground | WC3_SPLASH_FLAG_FRIEND));
    T_ASSERT(!S_AttackAreaAllows(fix.caster, fix.target, ground | WC3_SPLASH_FLAG_ENEMY));
    T_ASSERT(S_SpellIsFriend(fix.caster, fix.target));
    level.alliances[0][1] = POT_ALLY;
    T_ASSERT(S_AttackAreaAllows(fix.caster, fix.target, ground | WC3_SPLASH_FLAG_FRIEND));
    T_ASSERT(!S_AttackAreaAllows(fix.caster, fix.target, ground | WC3_SPLASH_FLAG_NEUTRAL));
    pot_end(&fix, 1);
}

/* Thunder Clap, whose list names `neutral`, hits a player who is only passive as it hits an enemy, and no ally. */
TEST(wc3_passive_only_targets, thunder_clap_hits_a_player_only_passive) {
    uint32_t const given[] = { 0, POT_PASSIVE, POT_ALLY };
    FOR_LOOP(i, 3) {
        potFix_t fix;
        pot_begin(&fix, 1, given[i]);
        T_ASSERT(unit_issueimmediateorder(fix.caster, "thunderclap"));
        FOR_LOOP(n, 20) level.time += FRAMETIME, level.framenum++, G_RunEntities();
        T_ASSERT(given[i] == POT_ALLY ? fix.target->health.value >= 200 : fix.target->health.value < 200);
        pot_end(&fix, 1);
    }
}

/* Healing Wave jumps to friends and Inner Fire's autocast looks for a fighting one: no player only passive is. */
TEST(wc3_passive_only_targets, helpful_jumps_and_autocast_keep_to_friends) {
    potFix_t fix;
    pot_begin(&fix, 1, POT_PASSIVE);
    T_ASSERT(!S_SpellBounceTargetAllowed(fix.caster, POT_FIRE, fix.caster, fix.target, 500, true));
    T_ASSERT(!S_SpellBounceTargetAllowed(fix.caster, POT_BOLT, fix.caster, fix.target, 500, false));
    level.alliances[0][1] = POT_ALLY;
    T_ASSERT(S_SpellBounceTargetAllowed(fix.caster, POT_FIRE, fix.caster, fix.target, 500, true));
    level.alliances[0][1] = 0;
    T_ASSERT(S_SpellBounceTargetAllowed(fix.caster, POT_BOLT, fix.caster, fix.target, 500, false));
    pot_end(&fix, 1);
}

/* Holy Light hurts an undead unit of a player who is only passive and heals a living one. */
TEST(wc3_passive_only_targets, holy_light_heals_the_living_and_hurts_the_undead) {
    static UnitData_t const ghoul = { .moveTypeName = "foot", .race = "undead" };
    FOR_LOOP(undead, 2) {
        potFix_t fix;
        pot_begin(&fix, 1, POT_PASSIVE);
        if (undead) fix.target->data.UnitData = &ghoul;
        T_EQ(G_UnitIsUndead(fix.target), undead == 1);
        T_ASSERT(G_IssueUnitTargetOrder(fix.caster, "holybolt", fix.target, false, 0));
        FOR_LOOP(i, 20) level.time += FRAMETIME, level.framenum++, G_RunEntities();
        T_ASSERT(undead ? fix.target->health.value < 200 : fix.target->health.value > 200);
        pot_end(&fix, 1);
    }
}
#endif
