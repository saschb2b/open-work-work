#ifdef BZ_TESTS
#include "t_utils.h"

static UnitBalance_t phr_archmage = {
    .maxHealth = 450, .maxMana = 285, .healthRegen = 0.25f, .manaRegen = 0.01f,
    .strength = 14, .agility = 17, .intelligence = 19,
    .strengthPerLevel = 1.8f, .agilityPerLevel = 1.0f, .intelligencePerLevel = 3.2f,
};

static UnitBalance_t phr_priest = {
    .maxHealth = 290, .maxMana = 200, .healthRegen = 0.25f, .manaRegen = 0.67f,
};

static edict_t *phr_make(bool hero) {
    edict_t *unit = alloc_test_unit(hero ? MAKEFOURCC('H','a','m','g') : MAKEFOURCC('h','m','p','r'), 0, 0);
    UnitBalance_t const *balance = hero ? &phr_archmage : &phr_priest;
    unit->data.UnitBalance = balance;
    unit->health.max_value = balance->maxHealth;
    unit->mana.max_value = balance->maxMana;
    unit->unit_state->hero.level = hero ? 1 : 0;
    unit->unit_state->hero.str = balance->strength;
    unit->unit_state->hero.agi = balance->agility;
    unit->unit_state->hero.intel = balance->intelligence;
    return unit;
}

static void phr_sample(edict_t *unit, float hp_per_second, float mana_per_second) {
    unit->health.value = 1.0f;
    unit->mana.value = 1.0f;
    FOR_LOOP(i, 1000 / FRAMETIME) {
        level.time += FRAMETIME;
        G_RunEntity(unit);
    }
    T_FEQ(unit->health.value - 1.0f, hp_per_second, 0.01f);
    T_FEQ(unit->mana.value - 1.0f, mana_per_second, 0.02f);
}

TEST(wc3_paused_hero_regeneration, creation_later_pause_and_unpause) {
    reset_entities();
    setup_test_world();
    edict_t *hero = phr_make(true);
    edict_t *priest = phr_make(false);
    G_PauseUnit(hero, true);
    phr_sample(hero, 0.25f, 0.0f);
    G_PauseUnit(hero, false);
    phr_sample(hero, 0.95f, 0.95f);
    G_PauseUnit(hero, true);
    phr_sample(hero, 0.25f, 0.0f);
    phr_sample(priest, 0.25f, 0.67f);
    G_PauseUnit(priest, true);
    phr_sample(priest, 0.25f, 0.67f);
}

TEST(wc3_paused_hero_regeneration, attributes_and_level_refresh_their_own_rates) {
    reset_entities();
    setup_test_world();
    edict_t *hero = phr_make(true);
    G_PauseUnit(hero, true);
    G_HeroSetBaseAttribute(hero, 1, 30, true);
    phr_sample(hero, 0.25f, 0.0f);
    G_HeroSetBaseAttribute(hero, 0, 30, true);
    phr_sample(hero, 1.75f, 0.0f);
    G_PauseUnit(hero, true);
    phr_sample(hero, 1.75f, 0.0f);
    G_HeroSetBaseAttribute(hero, 2, 30, true);
    phr_sample(hero, 1.75f, 1.50f);
    G_PauseUnit(hero, false);
    G_PauseUnit(hero, true);
    phr_sample(hero, 0.25f, 0.0f);

    edict_t *leveled = phr_make(true);
    G_PauseUnit(leveled, true);
    G_HeroApplyLevel(leveled, 2);
    phr_sample(leveled, 1.0f, 1.10f);
}

TEST(wc3_paused_hero_regeneration, independent_attribute_refreshes_survive_a_save) {
    static char const balance[] =
        "ID;PWXL;N;EB2;V\n"
        "C;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"STR\"\nC;Y1;X3;K\"INT\"\n"
        "C;Y1;X4;K\"regenHP\"\nC;Y1;X5;K\"regenMana\"\n"
        "C;Y2;X1;K\"Hamg\"\nC;Y2;X2;K14\nC;Y2;X3;K19\nC;Y2;X4;K0.25\nC;Y2;X5;K0.01\nE\n";
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(balance);
    slkTestData_t *old = G_SetSLKRows("UnitBalance", rows);
    edict_t *strength = phr_make(true);
    edict_t *intelligence = phr_make(true);
    edict_t *control = phr_make(true);
    uint32_t const strength_index = strength->s.number;
    uint32_t const intelligence_index = intelligence->s.number;
    uint32_t const control_index = control->s.number;
    G_PauseUnit(strength, true);
    G_PauseUnit(intelligence, true);
    G_PauseUnit(control, true);
    G_HeroSetBaseAttribute(strength, 0, phr_archmage.strength, true);
    G_HeroSetBaseAttribute(intelligence, 2, phr_archmage.intelligence, true);
    phr_sample(strength, 0.95f, 0.0f);
    phr_sample(intelligence, 0.25f, 0.95f);
    phr_sample(control, 0.25f, 0.0f);
    cstring_t file = Test_TempPath("paused-hero-regeneration.sav");
    T_ASSERT(WriteGame(file));
    G_PauseUnit(strength, false);
    G_PauseUnit(intelligence, false);
    G_PauseUnit(control, false);
    T_ASSERT(ReadGame(file));
    phr_sample(g_edicts + strength_index, 0.95f, 0.0f);
    phr_sample(g_edicts + intelligence_index, 0.25f, 0.95f);
    phr_sample(g_edicts + control_index, 0.25f, 0.0f);
    G_SetSLKRows("UnitBalance", old);
    free_slk_rows(rows);
}
#endif
