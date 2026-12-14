/*
 * t_control_magic_life.c - how long a summon taken by Control Magic lives (#2271). In 1.29.2 a summon with no timed
 * life carries the ability's BuffID (Bcmg) and dies when Dur runs out; one with a timed life gets it back whole,
 * counted from the cast, and no Bcmg (tools/parity/probes/control-magic-life.j). Ours kept the summon forever, or
 * left its timed life running from before.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define CML_DUR 45 // seconds; the fixture's non-stock Dur (stock Acmg has 60), how long the taken summon lives
#define CML_TIMED 70 // seconds; the script's timed life, longer than CML_DUR so its restart is told apart
#define CML_WAIT 20 // seconds; how long the timed summon has lived before the cast

static char const cml_abilities[] =
    "ID;PWXL;N;EBB;Y2;X10\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"Cost1\"\n"
    "C;Y1;X6;K\"Cool1\"\nC;Y1;X7;K\"Rng1\"\nC;Y1;X8;K\"Dur1\"\nC;Y1;X9;K\"BuffID1\"\nC;Y1;X10;K\"DataB1\"\n"
    "C;Y2;X1;K\"Acmg\"\nC;X2;K\"Acmg\"\nC;X3;K1\nC;X4;K\"air,ground,enemy,neutral,summoned\"\nC;X5;K0\n"
    "C;X6;K5\nC;X7;K700\nC;X8;K45\nC;X9;K\"Bcmg\"\nC;X10;K0.45\nE\n";
static UnitAbilities_t const cml_caster = { .abilList = "Acmg" };

static cstring_t const cml_script =
    "globals\n  unit added = null\n  unit timed = null\nendglobals\n"
    "function main takes nothing returns nothing\n"
    "  set added = CreateUnit(Player(1), 'hfoo', 300, 0, 0)\n"
    "  call UnitAddType(added, UNIT_TYPE_SUMMONED)\n"
    "  set timed = CreateUnit(Player(1), 'hfoo', 0, 300, 0)\n"
    "  call UnitApplyTimedLife(timed, 'BTLF', 70)\n"
    "endfunction\n";

typedef struct { slkTestData_t *rows, *old; edict_t *caster, *added, *timed; } cmlFix_t;

/* Player 0's caster at the origin with Control Magic; the script's two Footmen of player 1 east and north. */
static void cml_begin(cmlFix_t *fix) {
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(fix, 0, sizeof(*fix));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    T_ASSERT(run_test_jass(cml_script));
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o'))
        *(ent->s.origin2.x > 100.0f ? &fix->added : &fix->timed) = ent;
    T_NOT_NULL(fix->added); T_NOT_NULL(fix->timed);
    fix->rows = parse_slk_string(cml_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    fix->caster = alloc_test_unit(MAKEFOURCC('o','s','h','m'), 0, 0);
    fix->caster->s.player = 0; fix->caster->svflags |= SVF_MONSTER; fix->caster->targtype = TARG_GROUND;
    fix->caster->stand = unit_stand; fix->caster->think = monster_think; fix->caster->movetype = MOVETYPE_STEP;
    fix->caster->data.UnitAbilities = &cml_caster;
    fix->caster->mana.value = fix->caster->mana.max_value = 1000;
    fix->caster->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A','c','m','g'), .level = 1);
    gi.LinkEntity(fix->caster); fix->caster->stand(fix->caster);
    /* The fixture's Footman row has no targType; a stock one is ground. */
    if (fix->added) fix->added->targtype = TARG_GROUND;
    if (fix->timed) fix->timed->targtype = TARG_GROUND;
}

static void cml_end(cmlFix_t *fix) {
    G_SetSLKRows("AbilityData", fix->old); free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

static void cml_run(float secs) {
    FOR_LOOP(i, (uint32_t)(secs * 1000.0f / FRAMETIME)) level.time += FRAMETIME, level.framenum++, G_RunEntities();
}

/* The summon without a timed life carries Bcmg and dies when Dur runs out, not before. */
TEST(wc3_control_magic_life, a_summon_without_timed_life_dies_after_dur) {
    cmlFix_t fix;
    cml_begin(&fix);
    if (!fix.added) return cml_end(&fix);
    T_ASSERT(S_CastUnitTargetSpell(fix.caster, MAKEFOURCC('A','c','m','g'), fix.added));
    T_EQ(fix.added->s.player, 0u);
    T_NOT_NULL(unit_findstatus(fix.added, MAKEFOURCC('B','c','m','g')));
    T_NULL(unit_findstatus(fix.added, MAKEFOURCC('B','T','L','F')));
    cml_run(CML_DUR - 1);
    T_ASSERT(!M_IsDead(fix.added));
    cml_run(2);
    T_ASSERT(M_IsDead(fix.added));
    cml_end(&fix);
}

/* The timed summon lives its whole timed life again from the cast, and carries no Bcmg. */
TEST(wc3_control_magic_life, a_timed_summon_gets_its_whole_timed_life_back) {
    cmlFix_t fix;
    cml_begin(&fix);
    if (!fix.timed) return cml_end(&fix);
    cml_run(CML_WAIT);
    T_ASSERT(S_CastUnitTargetSpell(fix.caster, MAKEFOURCC('A','c','m','g'), fix.timed));
    T_EQ(fix.timed->s.player, 0u);
    T_NULL(unit_findstatus(fix.timed, MAKEFOURCC('B','c','m','g')));
    cml_run(CML_TIMED - 1);
    T_ASSERT(!M_IsDead(fix.timed));
    cml_run(2);
    T_ASSERT(M_IsDead(fix.timed));
    cml_end(&fix);
}
#endif
