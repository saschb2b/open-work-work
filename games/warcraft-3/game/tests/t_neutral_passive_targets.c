/*
 * t_neutral_passive_targets.c - a spell whose targets list `neutral` at a Neutral Passive unit (#1660). In 1.29.2 a
 * player's Polymorph, Cripple, Curse, Faerie Fire, Cyclone, Ensnare and Web took a Neutral Passive target, and Slow
 * (no `neutral`) refused it (tools/parity/probes/unit-buff-timers.j). Ours refused them all: `neutral` read the map's
 * playerType for the target's slot, and a melee map describes none of the four neutral slots (24-27).
 * docs/games/warcraft-3/spell-target-refusals.md
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define NPT_POLY MAKEFOURCC('A','p','l','y') // rawcode; Polymorph, targs with `neutral`
#define NPT_SLOW MAKEFOURCC('A','s','l','o') // rawcode; Slow, targs without `neutral`
#define NPT_FRAMES 20 // frames; 2 s, past the fixture's cast point

/* Stock targs; non-stock Dur, and a Peon for every morph form (the fixture has no sheep model). */
static char const npt_abilities[] =
    "ID;PWXL;N;EBB;Y3;X14\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"Cost1\"\n"
    "C;Y1;X6;K\"Cool1\"\nC;Y1;X7;K\"Rng1\"\nC;Y1;X8;K\"Dur1\"\nC;Y1;X9;K\"BuffID1\"\n"
    "C;Y1;X10;K\"DataA1\"\nC;Y1;X11;K\"DataB1\"\nC;Y1;X12;K\"DataC1\"\nC;Y1;X13;K\"DataD1\"\nC;Y1;X14;K\"DataE1\"\n"
    "C;Y2;X1;K\"Aply\"\nC;X2;K\"Aply\"\nC;X3;K1\nC;X4;K\"air,ground,enemy,neutral,nonancient,organic\"\nC;X5;K10\n"
    "C;X6;K0\nC;X7;K500\nC;X8;K23\nC;X9;K\"Bply\"\n"
    "C;X10;K5\nC;X11;K\"opeo\"\nC;X12;K\"opeo\"\nC;X13;K\"opeo\"\nC;X14;K\"opeo\"\n"
    "C;Y3;X1;K\"Aslo\"\nC;X2;K\"Aslo\"\nC;X3;K1\nC;X4;K\"air,ground,enemy\"\nC;X5;K10\n"
    "C;X6;K0\nC;X7;K500\nC;X8;K23\nC;X9;K\"Bslo\"\nE\n";
/* HumanAbilityFunc.txt's orders. */
static char const npt_profile[] = "[Aply]\nOrder=polymorph\n[Aslo]\nOrder=slow\n";
static UnitAbilities_t const npt_caster = { .abilList = "Aply,Aslo" };
static UnitData_t const npt_foot = { .moveTypeName = "foot" };

typedef struct { slkTestData_t *rows, *old; edict_t *caster, *target; } nptFix_t;

/* Player 0's Sorceress and a Neutral Passive Footman 200 east, on a map that describes only players 0 and 1. */
static void npt_begin(nptFix_t *fix) {
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    T_EQ(level.mapinfo->players[PLAYER_NEUTRAL_PASSIVE].playerType, kPlayerTypeNone);
    fix->rows = parse_slk_string(npt_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    T_ASSERT(G_TestPushAbilityConfig(npt_profile));
    fix->caster = alloc_test_unit(MAKEFOURCC('h','s','o','r'), 0, 0);
    fix->caster->s.player = 0; fix->caster->svflags |= SVF_MONSTER; fix->caster->targtype = TARG_GROUND;
    fix->caster->stand = unit_stand; fix->caster->think = monster_think; fix->caster->movetype = MOVETYPE_STEP;
    fix->caster->data.UnitAbilities = &npt_caster;
    fix->caster->mana.value = fix->caster->mana.max_value = 500;
    fix->caster->unit_state->ranks[0] = MAKE(heroability_t, .code = NPT_POLY, .level = 1);
    fix->caster->unit_state->ranks[1] = MAKE(heroability_t, .code = NPT_SLOW, .level = 1);
    gi.LinkEntity(fix->caster); fix->caster->stand(fix->caster);
    fix->target = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 200, 0);
    fix->target->s.player = PLAYER_NEUTRAL_PASSIVE; fix->target->svflags |= SVF_MONSTER;
    fix->target->targtype = TARG_GROUND; fix->target->data.UnitData = &npt_foot;
    fix->target->health.value = fix->target->health.max_value = 420;
    gi.LinkEntity(fix->target);
}

static void npt_end(nptFix_t *fix) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", fix->old); free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

/* "polymorph" at the Neutral Passive Footman is taken and turns it. */
TEST(wc3_neutral_passive_targets, a_neutral_spell_takes_a_neutral_passive_unit) {
    nptFix_t fix;
    npt_begin(&fix);
    T_ASSERT(S_SpellAllowsTarget(NPT_POLY, fix.caster, fix.target));
    T_ASSERT(G_IssueUnitTargetOrder(fix.caster, "polymorph", fix.target, false, 0));
    FOR_LOOP(i, NPT_FRAMES) level.time += FRAMETIME, level.framenum++, G_RunEntities();
    T_ASSERT(S_UnitPolymorphed(fix.target));
    npt_end(&fix);
}

/* "slow" names no `neutral` and stays refused, as in 1.29.2. */
TEST(wc3_neutral_passive_targets, a_spell_without_neutral_refuses_it) {
    nptFix_t fix;
    npt_begin(&fix);
    T_ASSERT(!S_SpellAllowsTarget(NPT_SLOW, fix.caster, fix.target));
    T_ASSERT(!G_IssueUnitTargetOrder(fix.caster, "slow", fix.target, false, 0));
    npt_end(&fix);
}
#endif
