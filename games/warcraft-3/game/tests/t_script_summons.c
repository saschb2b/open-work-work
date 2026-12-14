/*
 * t_script_summons.c - units a script makes summoned (#1741). In 1.29.2 a unit made by CreateUnit plus
 * UnitAddType(u, UNIT_TYPE_SUMMONED) or UnitApplyTimedLife(u, 'BTLF', t) is a summon to every spell: it reads
 * IsUnitType(u, UNIT_TYPE_SUMMONED), Purge and Dispel Magic hurt it, and Dispel Magic, Devour Magic and Control Magic
 * take it as their target (tools/parity/probes/unit-buff-timers-3.j). Ours counted only units an ability summoned.
 * docs/games/warcraft-3/dispel-magic.md#summoned-predicate
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define SSM_LIFE 500.0f // hit points; the targets' life, above every fixture's summon damage
#define SSM_FRAMES 60 // frames; 6 s, long enough for every fixture cast to land
#define SSM_REGEN 5.0f // hit points; what a Footman regenerates over SSM_FRAMES after the hit (about 3)

/* Non-stock DataC (Purge), DataB (Dispel, Abolish) and DataE (Devour), so the tests cannot pass on retail's values. */
static char const ssm_abilities[] =
    "ID;PWXL;N;EBB;Y6;X15\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"Cost1\"\n"
    "C;Y1;X6;K\"Cool1\"\nC;Y1;X7;K\"Rng1\"\nC;Y1;X8;K\"Area1\"\nC;Y1;X9;K\"Dur1\"\nC;Y1;X10;K\"BuffID1\"\n"
    "C;Y1;X11;K\"DataA1\"\nC;Y1;X12;K\"DataB1\"\nC;Y1;X13;K\"DataC1\"\nC;Y1;X14;K\"DataE1\"\nC;Y1;X15;K\"HeroDur1\"\n"
    "C;Y2;X1;K\"Apg2\"\nC;X2;K\"Aprg\"\nC;X3;K1\nC;X4;K\"air,ground,ward,vuln,invu,tree,friend,enemy\"\nC;X5;K10\n"
    "C;X6;K0\nC;X7;K700\nC;X9;K12\nC;X10;K\"Bprg\"\nC;X11;K0.5\nC;X13;K177\nC;X15;K4\n"
    "C;Y3;X1;K\"Adis\"\nC;X2;K\"Adis\"\nC;X3;K1\nC;X4;K\"air,ground,ward,invu,vuln\"\nC;X5;K10\n"
    "C;X6;K0\nC;X7;K700\nC;X8;K150\nC;X12;K111\n"
    "C;Y4;X1;K\"Advm\"\nC;X2;K\"Advm\"\nC;X3;K1\nC;X4;K\"air,ground,ward,invu,vuln,tree\"\nC;X5;K0\n"
    "C;X6;K0\nC;X7;K700\nC;X8;K150\nC;X14;K91\n"
    "C;Y5;X1;K\"Acmg\"\nC;X2;K\"Acmg\"\nC;X3;K1\nC;X4;K\"air,ground,friend,enemy,neutral,summoned,ward\"\nC;X5;K0\n"
    "C;X6;K5\nC;X7;K700\nC;X9;K60\nC;X12;K0.45\n"
    "C;Y6;X1;K\"Aadm\"\nC;X2;K\"Aadm\"\nC;X3;K1\nC;X4;K\"air,ground,friend,enemy,vuln,invu\"\nC;X5;K10\n"
    "C;X6;K0\nC;X7;K700\nC;X12;K133\nE\n";
/* The stock profiles' orders (HumanAbilityFunc.txt). Devour Magic's names none: the order table binds it. */
static char const ssm_profile[] = "[Adis]\nOrder=dispel\n[Advm]\nButtonpos=0,2\n[Acmg]\nOrder=controlmagic\n";
static UnitAbilities_t const ssm_caster = { .abilList = "Apg2,Adis,Advm,Acmg,Aadm" };
static uint32_t const ssm_codes[] = { MAKEFOURCC('A','p','g','2'), MAKEFOURCC('A','d','i','s'), MAKEFOURCC('A','d','v','m'), MAKEFOURCC('A','c','m','g'), MAKEFOURCC('A','a','d','m') };

static cstring_t const ssm_script =
    "globals\n  unit added = null\n  unit timed = null\nendglobals\n"
    "function main takes nothing returns nothing\n"
    "  set added = CreateUnit(Player(1), 'hfoo', 300, 0, 0)\n"
    "  call UnitAddType(added, UNIT_TYPE_SUMMONED)\n"
    "  set timed = CreateUnit(Player(1), 'hfoo', 0, 300, 0)\n"
    "  call UnitApplyTimedLife(timed, 'BTLF', 70)\n"
    "endfunction\n"
    "function summoned takes nothing returns nothing\n"
    "  call BJassAssert(IsUnitType(added, UNIT_TYPE_SUMMONED), \"added not SUMMONED\")\n"
    "  call BJassAssert(IsUnitType(timed, UNIT_TYPE_SUMMONED), \"timed not SUMMONED\")\n"
    "endfunction\n";

typedef struct { slkTestData_t *rows, *old; edict_t *caster, *added, *timed; } ssmFix_t;

/* Player 0's caster at the origin with all four spells; the script's two Footmen of player 1 east and north. */
static void ssm_begin(ssmFix_t *fix) {
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(fix, 0, sizeof(*fix));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    T_ASSERT(run_test_jass(ssm_script));
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('h','f','o','o'))
        *(ent->s.origin2.x > 100.0f ? &fix->added : &fix->timed) = ent;
    T_NOT_NULL(fix->added); T_NOT_NULL(fix->timed);
    fix->rows = parse_slk_string(ssm_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    T_ASSERT(G_TestPushAbilityConfig(ssm_profile));
    fix->caster = alloc_test_unit(MAKEFOURCC('o','s','h','m'), 0, 0);
    fix->caster->s.player = 0; fix->caster->svflags |= SVF_MONSTER; fix->caster->targtype = TARG_GROUND;
    fix->caster->stand = unit_stand; fix->caster->think = monster_think; fix->caster->movetype = MOVETYPE_STEP;
    fix->caster->data.UnitAbilities = &ssm_caster;
    fix->caster->mana.value = fix->caster->mana.max_value = 1000;
    FOR_LOOP(i, sizeof(ssm_codes) / sizeof(*ssm_codes)) fix->caster->unit_state->ranks[i] = MAKE(heroability_t, .code = ssm_codes[i], .level = 1);
    gi.LinkEntity(fix->caster); fix->caster->stand(fix->caster);
    /* The fixture's Footman row has no targType; a stock one is ground. */
    if (fix->added) fix->added->targtype = TARG_GROUND, fix->added->health.value = fix->added->health.max_value = SSM_LIFE;
    if (fix->timed) fix->timed->targtype = TARG_GROUND, fix->timed->health.value = fix->timed->health.max_value = SSM_LIFE;
}

static void ssm_end(ssmFix_t *fix) {
    G_TestPopAbilityConfig();
    G_SetSLKRows("AbilityData", fix->old); free_slk_rows(fix->rows);
    reset_entities(); setup_test_world();
}

static void ssm_run(void) {
    FOR_LOOP(i, SSM_FRAMES) level.time += FRAMETIME, level.framenum++, G_RunEntities(), CM_ProcessPathJobs(65536);
}

/* Both read IsUnitType(u, UNIT_TYPE_SUMMONED); the timed one read false. */
TEST(wc3_script_summons, both_read_unit_type_summoned) {
    ssmFix_t fix;
    ssm_begin(&fix);
    jass_callbyname(level.vm, "summoned", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "JASS: %s\n", jass_rterror_message(level.vm));
    jass_rterror_clear(level.vm);
    ssm_end(&fix);
}

/* Purge deals its DataC to both, as to any hostile summon. */
TEST(wc3_script_summons, purge_hurts_both) {
    ssmFix_t fix;
    ssm_begin(&fix);
    if (!fix.added || !fix.timed) return ssm_end(&fix);
    T_ASSERT(S_CastUnitTargetSpell(fix.caster, MAKEFOURCC('A','p','g','2'), fix.added));
    S_SpellEndCooldown(fix.caster, MAKEFOURCC('A','p','g','2'));
    T_ASSERT(S_CastUnitTargetSpell(fix.caster, MAKEFOURCC('A','p','g','2'), fix.timed));
    T_FEQ(fix.added->health.value, SSM_LIFE - 177.0f, 1.0f);
    T_FEQ(fix.timed->health.value, SSM_LIFE - 177.0f, 1.0f);
    ssm_end(&fix);
}

/* Abolish Magic deals its DataB to one. */
TEST(wc3_script_summons, abolish_magic_hurts_one) {
    ssmFix_t fix;
    ssm_begin(&fix);
    if (!fix.timed) return ssm_end(&fix);
    T_ASSERT(S_CastUnitTargetSpell(fix.caster, MAKEFOURCC('A','a','d','m'), fix.timed));
    T_FEQ(fix.timed->health.value, SSM_LIFE - 133.0f, 1.0f);
    ssm_end(&fix);
}

/* "dispel" at the unit is taken and its DataB lands on it. */
TEST(wc3_script_summons, the_dispel_order_at_one_is_taken_and_hurts_it) {
    ssmFix_t fix;
    ssm_begin(&fix);
    if (!fix.added) return ssm_end(&fix);
    T_ASSERT(G_IssueUnitTargetOrder(fix.caster, "dispel", fix.added, false, 0));
    ssm_run();
    T_FEQ(fix.added->health.value, SSM_LIFE - 111.0f, SSM_REGEN);
    ssm_end(&fix);
}

/* "devourmagic" at the unit is taken and its DataE lands on it. */
TEST(wc3_script_summons, the_devour_magic_order_at_one_is_taken_and_hurts_it) {
    ssmFix_t fix;
    ssm_begin(&fix);
    if (!fix.timed) return ssm_end(&fix);
    T_ASSERT(G_IssueUnitTargetOrder(fix.caster, "devourmagic", fix.timed, false, 0));
    ssm_run();
    T_FEQ(fix.timed->health.value, SSM_LIFE - 91.0f, SSM_REGEN);
    ssm_end(&fix);
}

/* "controlmagic" takes either and hands it to the caster's player. */
TEST(wc3_script_summons, control_magic_takes_both) {
    ssmFix_t fix;
    ssm_begin(&fix);
    if (!fix.added || !fix.timed) return ssm_end(&fix);
    T_ASSERT(G_IssueUnitTargetOrder(fix.caster, "controlmagic", fix.added, false, 0));
    ssm_run();
    T_EQ(fix.added->s.player, 0u);
    S_SpellEndCooldown(fix.caster, MAKEFOURCC('A','c','m','g'));
    T_ASSERT(G_IssueUnitTargetOrder(fix.caster, "controlmagic", fix.timed, false, 0));
    ssm_run();
    T_EQ(fix.timed->s.player, 0u);
    ssm_end(&fix);
}
#endif
