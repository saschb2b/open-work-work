/*
 * t_sleep_spell.c - what Sleep leaves on its target (#2156). In 1.29.2 a Footman slept by a level-1 Dreadlord
 * carries BUsl and, for the 2 s of DataA, BUsp ("SleepPause", the BuffID's second token), takes no damage during
 * those 2 s and answers IsUnitType(UNIT_TYPE_SLEEPING) true (tools/parity/probes/sleep-spell.j). The engine named
 * the grace BUst, which no BuffID gives, and answered SLEEPING only for creeps' night sleep.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define SSP_GRACE 3.0f // seconds; the fixture's DataA, not stock's 2 so a hardcoded grace fails
#define SSP_BUSP MAKEFOURCC('B','U','s','p') // fourcc; the BuffID's second token, the grace
#define SSP_BUST MAKEFOURCC('B','U','s','t') // fourcc; the code the engine gave the grace before #2156

/* AUsl rank 1 as 1.29.2's but for DataA: 15 s on units, 4 s on heroes, BuffID BUsl,BUsp,Bust. */
static char const ssp_abilities[] =
    "ID;PWXL;N;E\nB;X8;Y2;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Rng1\"\nC;X5;K\"Dur1\"\nC;X6;K\"HeroDur1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"BuffID1\"\n"
    "C;X1;Y2;K\"AUsl\"\nC;X2;K\"AUsl\"\nC;X3;K\"air,ground,enemy,organic,neutral\"\nC;X4;K800\nC;X5;K15\n"
    "C;X6;K4\nC;X7;K3\nC;X8;K\"BUsl,BUsp,Bust\"\n"
    "E\n";
static UnitAbilities_t const ssp_spells = { .abilList = "AUsl" };
static cstring_t const ssp_script =
    "function main takes nothing returns nothing\n"
    "endfunction\n"
    "function asleep takes nothing returns nothing\n"
    "  local group g = CreateGroup()\n"
    "  local unit target\n"
    "  call GroupEnumUnitsOfPlayer(g, Player(1), null)\n"
    "  set target = FirstOfGroup(g)\n"
    "  call BJassAssert(target != null, \"no target\")\n"
    "  call BJassAssert(IsUnitType(target, UNIT_TYPE_SLEEPING), \"SLEEPING while asleep\")\n"
    "  call BJassAssert(GetUnitAbilityLevel(target, 'BUsp') == 1, \"BUsp \" + I2S(GetUnitAbilityLevel(target, 'BUsp')))\n"
    "endfunction\n";

typedef struct { slkTestData_t *rows, *old; edict_t *caster, *target; } sspFix_t;

static void ssp_run(float seconds) {
    FOR_LOOP(i, (uint32_t)(seconds * 1000.0f / FRAMETIME + 0.5f)) level.time += FRAMETIME, level.framenum++, G_RunEntities();
}

/* Player 0's caster with Sleep 250 from player 1's Footman, which the script finds as player 1's one unit. */
static bool ssp_begin(sspFix_t *fix) {
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeHuman;
    fix->rows = parse_slk_string(ssp_abilities);
    fix->old = G_SetSLKRows("AbilityData", fix->rows);
    T_ASSERT(run_test_jass(ssp_script));
    fix->target = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 512, 512);
    fix->target->s.player = 1; fix->target->svflags |= SVF_MONSTER; fix->target->targtype = TARG_GROUND;
    fix->target->health.value = fix->target->health.max_value = 500;
    gi.LinkEntity(fix->target);
    fix->caster = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 262, 512);
    fix->caster->s.player = 0; fix->caster->svflags |= SVF_MONSTER; fix->caster->targtype = TARG_GROUND;
    fix->caster->health.value = fix->caster->health.max_value = 500;
    fix->caster->data.UnitAbilities = &ssp_spells;
    return S_CastUnitTargetSpell(fix->caster, FS_SLKKey("AUsl"), fix->target);
}

static void ssp_end(sspFix_t *fix) {
    reset_entities();
    G_SetSLKRows("AbilityData", fix->old);
    free_slk_rows(fix->rows);
}

/* The grace is the BuffID's second token for DataA seconds and takes no damage; the target reads SLEEPING. */
TEST(wc3_sleep_spell, the_grace_is_busp_for_data_a_and_the_target_reads_sleeping) {
    sspFix_t fix;
    float life;
    T_ASSERT(ssp_begin(&fix));
    T_NOT_NULL(unit_findstatus(fix.target, SSP_BUSP));
    T_ASSERT(!unit_findstatus(fix.target, SSP_BUST));
    jass_callbyname(level.vm, "asleep", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "JASS asleep: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    jass_rterror_clear(level.vm);
    life = fix.target->health.value;
    T_ASSERT(unit_hasstatusstate(fix.target, WC3_STATUS_STATE_INVULNERABLE));
    ssp_run(SSP_GRACE - 0.2f);
    T_NOT_NULL(unit_findstatus(fix.target, SSP_BUSP));
    ssp_run(0.4f);
    T_ASSERT(!unit_findstatus(fix.target, SSP_BUSP));
    T_ASSERT(!unit_hasstatusstate(fix.target, WC3_STATUS_STATE_INVULNERABLE));
    T_ASSERT(unit_hasstatusstate(fix.target, WC3_STATUS_STATE_SLEEPING));
    T_FEQ(fix.target->health.value, life, .001f);
    ssp_end(&fix);
}

/* A save in the grace keeps it: the loaded target is still invulnerable under BUsp, until DataA runs out. */
TEST(wc3_sleep_spell, the_grace_survives_a_save) {
    sspFix_t fix;
    cstring_t const path = Test_TempPath("ssp-save.bin");
    T_ASSERT(ssp_begin(&fix));
    ssp_run(1.0f);
    T_ASSERT(WriteGame(path));
    ssp_run(SSP_GRACE);
    T_ASSERT(!unit_hasstatusstate(fix.target, WC3_STATUS_STATE_INVULNERABLE));
    T_ASSERT(ReadGame(path));
    remove(path);
    T_NOT_NULL(unit_findstatus(fix.target, SSP_BUSP));
    T_ASSERT(unit_hasstatusstate(fix.target, WC3_STATUS_STATE_INVULNERABLE));
    ssp_run(SSP_GRACE - 1.0f + 0.2f);
    T_ASSERT(!unit_hasstatusstate(fix.target, WC3_STATUS_STATE_INVULNERABLE));
    ssp_end(&fix);
}
#endif
