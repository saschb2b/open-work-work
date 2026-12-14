#ifdef BZ_TESTS
/*
 * t_ams_real_pool.c: Anti-magic Shell's absorb pool is a real number and the shell ends when it runs out (#1829).
 *
 * tools/parity/probes/ams-fraction.j: three Footmen shielded with Aam2 (DataC 300) take magic spell damage, which
 * the shell absorbs before the 2.0 magic-against-Large factor. 1.29.2 lost nothing on six hits of 45.5 and 37.0 life
 * on the seventh, the 27 left in the pool taken off 45.5; on twelve hits of 33.3, nothing until the tenth, which lost
 * 66.0 (0.3 left). After hit 3 of 100 the pool stood at exactly 0 and the buff was gone already. Open Work Work took a
 * whole point per fractional hit (ceilf), leaking 43.0 on the seventh 45.5 and breaking on the ninth 33.3, and kept
 * an empty shell until the next hit.
 */
#include "test.h"
#include "t_utils.h"
#include "../skills/s_skills.h"

#define AMSP_AAM2 MAKEFOURCC('A', 'a', 'm', '2') // rawcode; TFT melee absorption Anti-magic Shell
#define AMSP_BAM2 MAKEFOURCC('B', 'a', 'm', '2') // rawcode; spell-damage absorption buff

/* Aam2 as 1.29.2 has it: a 300-point pool on Bams,Bam2. */
static char const amsp_slk[] =
    "ID;PWXL;N;EBB;Y2;X10\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs\"\nC;Y1;X5;K\"Cost1\"\n"
    "C;Y1;X6;K\"Rng1\"\nC;Y1;X7;K\"Dur1\"\nC;Y1;X8;K\"HeroDur1\"\nC;Y1;X9;K\"DataC1\"\nC;Y1;X10;K\"BuffID1\"\n"
    "C;Y2;X1;K\"Aam2\"\nC;Y2;X2;K\"Aams\"\nC;Y2;X3;K\"1\"\nC;Y2;X4;K\"air,ground,friend,self\"\nC;Y2;X5;K\"75\"\n"
    "C;Y2;X6;K\"500\"\nC;Y2;X7;K\"90\"\nC;Y2;X8;K\"90\"\nC;Y2;X9;K\"300\"\nC;Y2;X10;K\"Bams,Bam2\"\nE\n";

/* A Banshee-like caster shields a Footman of its own player; returns the shielded Footman. */
static edict_t *amsp_shielded(void) {
    edict_t *caster, *ally;
    reset_entities(); setup_test_world(); level.time = 1000;
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    caster = alloc_test_unit(MAKEFOURCC('u','b','a','n'), 0, 0);
    ally = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 64, 0);
    caster->s.player = ally->s.player = 0;
    caster->svflags |= SVF_MONSTER; ally->svflags |= SVF_MONSTER;
    caster->targtype = ally->targtype = TARG_GROUND;
    caster->unit_state->ranks[0] = MAKE(heroability_t, .code = AMSP_AAM2, .level = 1);
    caster->mana.value = caster->mana.max_value = 100;
    ally->health.value = ally->health.max_value = 500;
    T_ASSERT(S_CastUnitTargetSpell(caster, AMSP_AAM2, ally));
    T_EQ(G_UnitStatusLevel(ally, AMSP_BAM2), 1);
    return ally;
}

/* What a series of `count` hits of `hit` leaks past the shell on each, into `leak`. */
static void amsp_series(float hit, int count, float *leak) {
    slkTestData_t *rows = parse_slk_string(amsp_slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *unit = amsp_shielded();
    FOR_LOOP(i, count)
        leak[i] = S_AntiMagicShellAbsorb(unit, hit);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_ams_real_pool, fractional_hits_drain_the_pool_exactly) {
    float leak[12];
    amsp_series(45.5f, 8, leak);
    FOR_LOOP(i, 6) T_FEQ(leak[i], 0.0f, 0.001f);
    T_FEQ(leak[6], 18.5f, 0.01f); /* 1.29.2: 37.0 life after the 2.0 factor */
    T_FEQ(leak[7], 45.5f, 0.001f);
    amsp_series(33.3f, 11, leak);
    FOR_LOOP(i, 9) T_FEQ(leak[i], 0.0f, 0.001f);
    T_FEQ(leak[9], 33.0f, 0.01f); /* 1.29.2: 66.0 life */
    T_FEQ(leak[10], 33.3f, 0.001f);
}

TEST(wc3_ams_real_pool, the_shell_ends_when_its_pool_reaches_zero) {
    slkTestData_t *rows = parse_slk_string(amsp_slk), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *unit = amsp_shielded();
    T_FEQ(S_AntiMagicShellAbsorb(unit, 100.0f), 0.0f, 0.001f);
    T_FEQ(S_AntiMagicShellAbsorb(unit, 100.0f), 0.0f, 0.001f);
    T_EQ(G_UnitStatusLevel(unit, AMSP_BAM2), 1);
    T_FEQ(S_AntiMagicShellAbsorb(unit, 100.0f), 0.0f, 0.001f);
    T_EQ(G_UnitStatusLevel(unit, AMSP_BAM2), 0); /* 1.29.2: buff gone after the hit that empties it */
    T_FEQ(S_AntiMagicShellAbsorb(unit, 100.0f), 100.0f, 0.001f);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* A save keeps the fraction: 254.5 left after one 45.5 comes back as 254.5, not 254 or 255. */
TEST(wc3_ams_real_pool, a_save_keeps_a_fractional_pool) {
    slkTestData_t *rows = parse_slk_string(amsp_slk), *old = G_SetSLKRows("AbilityData", rows);
    cstring_t path = Test_TempPath("ams-real-pool.bin");
    edict_t *unit = amsp_shielded();
    T_FEQ(S_AntiMagicShellAbsorb(unit, 45.5f), 0.0f, 0.001f);
    T_ASSERT(WriteGame(path));
    memset(unit->unit_state->statuses, 0, sizeof(unit->unit_state->statuses));
    T_ASSERT(ReadGame(path));
    T_EQ(G_UnitStatusLevel(unit, AMSP_BAM2), 1);
    T_FEQ(S_AntiMagicShellAbsorb(unit, 254.0f), 0.0f, 0.001f);
    T_EQ(G_UnitStatusLevel(unit, AMSP_BAM2), 1);
    T_FEQ(S_AntiMagicShellAbsorb(unit, 1.0f), 0.5f, 0.001f);
    T_EQ(G_UnitStatusLevel(unit, AMSP_BAM2), 0);
    remove(path);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

#endif
