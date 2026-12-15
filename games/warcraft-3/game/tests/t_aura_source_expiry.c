#ifdef BZ_TESTS
#include "t_utils.h"

#define AFX_DEVOTION MAKEFOURCC('A', 'H', 'a', 'd')
#define AFX_JANGGO MAKEFOURCC('A', 'I', 'a', 'e')

static char const afx_abilities[] =
    "ID;PWXL;N;EBB;Y3;X6\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"Area1\"\n"
    "C;Y1;X5;K\"DataA1\"\nC;Y1;X6;K\"BuffID1\"\n"
    "C;Y2;X1;K\"AHad\"\nC;Y2;X2;K\"AHad\"\nC;Y2;X3;K1\nC;Y2;X4;K900\nC;Y2;X5;K1.5\nC;Y2;X6;K\"BHad\"\n"
    "C;Y3;X1;K\"AIae\"\nC;Y3;X2;K\"AOae\"\nC;Y3;X3;K1\nC;Y3;X4;K900\nC;Y3;X5;K0.1\nC;Y3;X6;K\"BOae\"\nE\n";

static edict_t *afx_pair(float x, uint32_t aura, edict_t **recipient) {
    edict_t *source = alloc_test_unit(MAKEFOURCC('H', 'p', 'a', 'l'), x, 0.0f);
    source->svflags |= SVF_MONSTER;
    source->data.UnitAbilities = NULL;
    source->unit_state->ranks[0] = MAKE(heroability_t, .code = aura, .level = 1);
    *recipient = alloc_test_unit(MAKEFOURCC('h', 'f', 'o', 'o'), x + 100.0f, 0.0f);
    return source;
}

static void afx_expect(edict_t *unit, bool applied) {
    level.framenum++;
    S_UpdateHeroAuraEffects(unit);
    T_FEQ(S_DevotionArmorBonus(unit), applied ? 1.5f : 0.0f, 0.001f);
    T_EQ(S_UnitHasAuraBuff(unit, MAKEFOURCC('B', 'H', 'a', 'd')), applied);
}

static void afx_expect_janggo(edict_t *unit, bool applied) {
    level.framenum++;
    S_UpdateHeroAuraEffects(unit);
    T_FEQ(S_EnduranceMoveBonus(unit), applied ? 0.1f : 0.0f, 0.001f);
    T_EQ(S_UnitHasAuraBuff(unit, MAKEFOURCC('B', 'O', 'a', 'e')), applied);
}

TEST(wc3_aura_source_expiry, leaving_range_retains_buff_through_one_missed_check) {
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(afx_abilities);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    edict_t *walker, *returning, *stationary;
    afx_pair(0.0f, AFX_JANGGO, &walker);
    afx_pair(4000.0f, AFX_JANGGO, &returning);
    afx_pair(8000.0f, AFX_JANGGO, &stationary);
    level.time = 100;
    afx_expect_janggo(walker, true);
    afx_expect_janggo(returning, true);
    afx_expect_janggo(stationary, true);
    walker->s.origin2.x = 1000.0f;
    returning->s.origin2.x = 5000.0f;
    level.time += AURA_UPDATE_MS;
    afx_expect_janggo(walker, true);
    afx_expect_janggo(returning, true);
    returning->s.origin2.x = 4100.0f;
    level.time += AURA_UPDATE_MS;
    afx_expect_janggo(walker, false);
    afx_expect_janggo(returning, true);
    afx_expect_janggo(stationary, true);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_aura_source_expiry, removal_or_death_leaves_the_recipient_buff_until_expiry) {
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(afx_abilities);
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    edict_t *removed, *killed, *later;
    edict_t *early_source = afx_pair(0.0f, AFX_DEVOTION, &removed);
    edict_t *dead_source = afx_pair(4000.0f, AFX_DEVOTION, &killed);
    edict_t *late_source = afx_pair(8000.0f, AFX_DEVOTION, &later);
    level.time = 100;
    afx_expect(removed, true);
    afx_expect(killed, true);
    afx_expect(later, true);
    level.time += 900;
    G_DeferScriptUnitRemoval(early_source);
    afx_expect(removed, true);
    G_RunDeferredFrees();
    dead_source->health.value = 0.0f;
    afx_expect(killed, true);
    level.time = 100 + AURA_UPDATE_MS;
    afx_expect(removed, true);
    afx_expect(killed, true);
    afx_expect(later, true);
    G_FreeEdict(late_source);
    afx_expect(later, true);
    level.time += AURA_UPDATE_MS;
    afx_expect(removed, false);
    afx_expect(killed, false);
    afx_expect(later, true);
    level.time += AURA_UPDATE_MS;
    afx_expect(later, false);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
