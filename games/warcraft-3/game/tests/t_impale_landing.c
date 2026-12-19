#ifdef BZ_TESTS

/* Impale's damage lands when the victim falls back down, and its stun runs the air time plus Dur (#1811). 1.29.2,
 * hero-effects-undead.j round "Impale" (level 1: 75 damage, Air Time DataD 1, Dur 2, HeroDur 1): the buff came on
 * at 0.60 s as the spikes reached a Footman, the damage at 1.41 s, and the buff went off at 3.6 s (an Archmage's at
 * 2.6 s). The engine dealt the damage on contact and stunned for Dur alone. */

#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define IML_BUIM MAKEFOURCC('B', 'U', 'i', 'm')

/* AUim level 1 as 1.29.2's row is shaped: 600 travel in 0.6 s, 75 damage, Air Time 1, Dur 2, HeroDur 1. */
static char const iml_slk[] =
    "ID;PWXL;N;EBB;Y2;X13\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\n"
    "C;Y1;X4;K\"DataA1\"\nC;Y1;X5;K\"DataB1\"\nC;Y1;X6;K\"DataC1\"\n"
    "C;Y1;X7;K\"Area1\"\nC;Y1;X8;K\"BuffID1\"\nC;Y1;X9;K\"Dur1\"\n"
    "C;Y1;X10;K\"HeroDur1\"\nC;Y1;X11;K\"levels\"\nC;Y1;X12;K\"Rng1\"\nC;Y1;X13;K\"DataD1\"\n"
    "C;Y2;X1;K\"AUim\"\nC;Y2;X2;K\"AUim\"\nC;Y2;X3;K\"ground,enemy,organic\"\n"
    "C;Y2;X4;K600\nC;Y2;X5;K0.6\nC;Y2;X6;K75\nC;Y2;X7;K80\n"
    "C;Y2;X8;K\"BUim\"\nC;Y2;X9;K2\nC;Y2;X10;K1\nC;Y2;X11;K1\nC;Y2;X12;K700\nC;Y2;X13;K1\nE\n";

static UnitBalance_t const iml_no_regen = { .healthRegenType = "none" };
static UnitAbilities_t const iml_spells = { .abilList = "AUim" };

static edict_t *iml_unit(float x, uint32_t player) {
    edict_t *u = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), x, 0);
    u->s.player = player; u->targtype = TARG_GROUND; u->svflags |= SVF_MONSTER;
    u->data.UnitBalance = (UnitBalance_t *)&iml_no_regen;
    u->health.value = u->health.max_value = 500;
    return u;
}

static void iml_run_to(uint32_t ms) {
    while (level.time < ms) { level.time += FRAMETIME; G_RunEntities(); }
}

TEST(wc3_impale_landing, damage_on_landing_and_stun_covers_air_time) {
    slkTestData_t *rows = parse_slk_string(iml_slk), *old;
    reset_entities(); setup_test_world();
    old = G_SetSLKRows("AbilityData", rows);
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    edict_t *lord = iml_unit(0, 0), *foot = iml_unit(80, 1);
    lord->data.UnitAbilities = &iml_spells;
    level.time = 1000;
    T_ASSERT(S_CastPointTargetSpell(lord, MAKEFOURCC('A', 'U', 'i', 'm'), &(vec2_t){ 700, 0 }));
    iml_run_to(1100); /* the spikes reach it: stunned and lifted, not yet hurt */
    T_NOT_NULL(unit_findstatus(foot, IML_BUIM));
    T_ASSERT(S_ImpaleIsAirborne(foot));
    T_FEQ(foot->health.value, 500.0f, 0.001f);
    iml_run_to(2000);
    T_FEQ(foot->health.value, 500.0f, 0.001f);
    iml_run_to(2200); /* landed: the damage */
    T_ASSERT(!S_ImpaleIsAirborne(foot));
    T_FEQ(foot->health.value, 425.0f, 0.001f);
    iml_run_to(4000); /* air 1 s + Dur 2 s from the hit at 1.1 s */
    T_ASSERT(unit_hasstatusstate(foot, WC3_STATUS_STATE_STUNNED));
    iml_run_to(4200);
    T_ASSERT(!unit_hasstatusstate(foot, WC3_STATUS_STATE_STUNNED));
    T_FEQ(foot->health.value, 425.0f, 0.001f);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* 1.29.2 (held-lift.j): paused 0.31 s into its second in the air, a unit was hurt 0.69 s after the unpause. */
TEST(wc3_impale_landing, a_paused_unit_lands_after_the_pause) {
    slkTestData_t *rows = parse_slk_string(iml_slk), *old;
    reset_entities(); setup_test_world();
    old = G_SetSLKRows("AbilityData", rows);
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    edict_t *lord = iml_unit(0, 0), *foot = iml_unit(80, 1);
    lord->data.UnitAbilities = &iml_spells;
    level.time = 1000;
    T_ASSERT(S_CastPointTargetSpell(lord, MAKEFOURCC('A', 'U', 'i', 'm'), &(vec2_t){ 700, 0 }));
    iml_run_to(1400);
    G_PauseUnit(foot, true);
    iml_run_to(4400);
    T_ASSERT(S_ImpaleIsAirborne(foot));
    T_FEQ(foot->health.value, 500.0f, 0.001f);
    G_PauseUnit(foot, false);
    iml_run_to(5000);
    T_FEQ(foot->health.value, 500.0f, 0.001f);
    iml_run_to(5200);
    T_FEQ(foot->health.value, 425.0f, 0.001f);
    iml_run_to(7000); /* the stun lasts longer by the pause too */
    T_ASSERT(unit_hasstatusstate(foot, WC3_STATUS_STATE_STUNNED));
    iml_run_to(7200);
    T_ASSERT(!unit_hasstatusstate(foot, WC3_STATUS_STATE_STUNNED));
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

/* The damage still falling survives a save with its source (save version 253), and lands after the load. */
TEST(wc3_impale_landing, pending_damage_survives_save) {
    cstring_t filename = Test_TempPath("wc3-save-impale-landing.bin");
    impaleLift_t *lift;
    reset_entities(); setup_test_world();
    edict_t *lord = iml_unit(0, 0), *foot = iml_unit(80, 1);
    level.time = 2200;
    lift = G_AddImpaleLift(foot);
    T_NOT_NULL(lift);
    if (!lift) return;
    *lift = MAKE(impaleLift_t, .component = lift->component, .start_ms = 2000, .end_ms = 3000, .peak_height = 120.0f,
                 .source = lord, .source_spawn_time = lord->spawn_time, .damage = 52.5f);
    T_ASSERT(WriteGame(filename));
    lift->damage = 0.0f; lift->source = NULL;
    T_ASSERT(ReadGame(filename));
    lift = G_GetImpaleLift(foot);
    T_NOT_NULL(lift);
    if (lift) {
        T_EQ(lift->source, lord);
        T_EQ(lift->source_spawn_time, lord->spawn_time);
        T_FEQ(lift->damage, 52.5f, 0.001f);
    }
    level.time = 3000;
    S_ImpaleLiftUpdate(foot);
    T_NULL(G_GetImpaleLift(foot));
    T_FEQ(foot->health.value, 500.0f - 52.5f, 0.001f);
    remove(filename);
}
#endif
