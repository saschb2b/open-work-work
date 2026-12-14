#ifdef BZ_TESTS

/* Damage over time ticks as it takes hold, then once a second (#1816). 1.29.2, hero-effects probes: Entangling Roots
 * level 1 (15/s, 9 s) ticked at 0.71, 1.71 ... nine times for 135 where the engine ticked at 1.8, 2.8 ... eight times
 * for 120. */

#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../skills/s_skills.h"

#define DFT_BEER MAKEFOURCC('B', 'E', 'e', 'r')

/* AEer level 1 as 1.29.2's row is shaped: 15 damage a second, Dur 9. */
static char const dft_roots_slk[] =
    "ID;PWXL;N;EBB;Y2;X8\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\nC;Y1;X4;K\"Dur1\"\nC;Y1;X5;K\"HeroDur1\"\n"
    "C;Y1;X6;K\"DataA1\"\nC;Y1;X7;K\"BuffID1\"\nC;Y1;X8;K\"Rng1\"\n"
    "C;Y2;X1;K\"AEer\"\nC;Y2;X2;K\"AEer\"\nC;Y2;X3;K\"ground,enemy,neutral\"\nC;Y2;X4;K9\nC;Y2;X5;K3\n"
    "C;Y2;X6;K15\nC;Y2;X7;K\"BEer\"\nC;Y2;X8;K800\nE\n";

static UnitBalance_t const dft_no_regen = { .healthRegenType = "none" };
static UnitAbilities_t const dft_keeper = { .abilList = "AEer" };

static edict_t *dft_unit(uint32_t class_id, uint32_t player, float x) {
    edict_t *u = alloc_test_unit(class_id, x, 0);
    u->s.player = player; u->svflags |= SVF_MONSTER; u->targtype = TARG_GROUND;
    u->health.value = u->health.max_value = 2000;
    u->mana.value = u->mana.max_value = 500;
    u->data.UnitBalance = (UnitBalance_t *)&dft_no_regen;
    return u;
}

static void dft_run_to(uint32_t ms) {
    while (level.time < ms) { level.time += FRAMETIME; G_RunEntities(); }
}

TEST(wc3_dot_first_tick, entangling_roots_ticks_as_it_takes_hold) {
    slkTestData_t *rows = parse_slk_string(dft_roots_slk), *old;
    reset_entities(); setup_test_world(); level.time = 1000;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    old = G_SetSLKRows("AbilityData", rows);
    edict_t *keeper = dft_unit(MAKEFOURCC('E', 'k', 'e', 'e'), 0, 0), *foot = dft_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 1, 64);
    keeper->data.UnitAbilities = &dft_keeper;
    keeper->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A', 'E', 'e', 'r'), .level = 1);
    T_ASSERT(S_CastUnitTargetSpell(keeper, MAKEFOURCC('A', 'E', 'e', 'r'), foot));
    dft_run_to(1300); /* the roots take hold: the first 15 at once */
    T_ASSERT(G_UnitStatusLevel(foot, DFT_BEER) > 0);
    T_FEQ(foot->health.value, 2000.0f - 15.0f, 0.01f);
    dft_run_to(12000); /* long after the 9 s */
    T_EQ(G_UnitStatusLevel(foot, DFT_BEER), 0);
    T_FEQ(foot->health.value, 2000.0f - 135.0f, 0.01f);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}

/* ANso level 1 as 1.29.2's row is shaped: 7.81 damage a second, every 1 s, for Dur 16. */
static char const dft_burn_slk[] =
    "ID;PWXL;N;EBB;Y2;X10\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"targs\"\nC;Y1;X4;K\"Dur1\"\nC;Y1;X5;K\"HeroDur1\"\n"
    "C;Y1;X6;K\"DataA1\"\nC;Y1;X7;K\"DataB1\"\nC;Y1;X8;K\"DataC1\"\nC;Y1;X9;K\"BuffID1\"\nC;Y1;X10;K\"Rng1\"\n"
    "C;Y2;X1;K\"ANso\"\nC;Y2;X2;K\"ANso\"\nC;Y2;X3;K\"air,ground,enemy,neutral,organic\"\nC;Y2;X4;K16\n"
    "C;Y2;X5;K7\nC;Y2;X6;K7.81\nC;Y2;X7;K1\nC;Y2;X8;K0.5\nC;Y2;X9;K\"BNso\"\nC;Y2;X10;K700\nE\n";

static UnitAbilities_t const dft_firelord = { .abilList = "ANso" };

/* Soul Burn: 1.29.2's level 1 dealt 125 (16 x 7.81, the first as it took hold); the engine 120 (15 x 8). */
TEST(wc3_dot_first_tick, soul_burn_ticks_as_it_takes_hold_and_keeps_fractions) {
    slkTestData_t *rows = parse_slk_string(dft_burn_slk), *old;
    reset_entities(); setup_test_world(); level.time = 1000;
    FOR_LOOP(i, 2) ((mapInfo_t *)level.mapinfo)->players[i].playerType = kPlayerTypeHuman;
    old = G_SetSLKRows("AbilityData", rows);
    edict_t *lord = dft_unit(MAKEFOURCC('N', 'f', 'i', 'r'), 0, 0), *foot = dft_unit(MAKEFOURCC('h', 'f', 'o', 'o'), 1, 64);
    lord->data.UnitAbilities = &dft_firelord;
    lord->unit_state->ranks[0] = MAKE(heroability_t, .code = MAKEFOURCC('A', 'N', 's', 'o'), .level = 1);
    T_ASSERT(S_CastUnitTargetSpell(lord, MAKEFOURCC('A', 'N', 's', 'o'), foot));
    dft_run_to(1300);
    T_FEQ(foot->health.value, 2000.0f - 7.81f, 0.01f);
    dft_run_to(20000);
    T_EQ(G_UnitStatusLevel(foot, MAKEFOURCC('B', 'N', 's', 'o')), 0);
    T_FEQ(foot->health.value, 2000.0f - 16.0f * 7.81f, 0.05f);
    G_SetSLKRows("AbilityData", old); free_slk_rows(rows);
}
#endif
