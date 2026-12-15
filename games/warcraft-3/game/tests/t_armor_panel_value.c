#ifdef BZ_TESTS

#include "t_utils.h"

void UI_TestFormatArmorValue(char *buffer, size_t buffer_size, edict_t const *ent);

static void armor_panel_expect(edict_t *unit, float base, float bonus, cstring_t expected) {
    char text[128];
    unit->unit_state->armor_value = base + bonus;
    unit->unit_state->temporary_armor_bonus = bonus;

    UI_TestFormatArmorValue(text, sizeof(text), unit);

    T_STREQ(text, expected);
    T_FEQ(G_UnitArmorValue(unit), base + bonus, 0.001f);
}

TEST(wc3_armor_panel_value, displays_rounded_base_and_preserves_combat_armor) {
    setup_test_world();
    edict_t *unit = alloc_test_unit(FS_SLKKey("hfoo"), 0, 0);

    armor_panel_expect(unit, 3.9f, 0.0f, "4");
    armor_panel_expect(unit, 3.49f, 0.0f, "3");
    armor_panel_expect(unit, 2.5f, 0.0f, "3");
    armor_panel_expect(unit, 3.5f, 0.0f, "4");
    armor_panel_expect(unit, -2.49f, 0.0f, "-2");
    armor_panel_expect(unit, -2.5f, 0.0f, "-3");
    armor_panel_expect(unit, -3.5f, 0.0f, "-4");
    armor_panel_expect(unit, -0.49f, 0.0f, "0");
    armor_panel_expect(unit, 2.0f, 0.0f, "2");
    armor_panel_expect(unit, 4.0f, 0.0f, "4");
}

TEST(wc3_armor_panel_value, displays_fractional_and_whole_bonuses_separately) {
    setup_test_world();
    edict_t *unit = alloc_test_unit(FS_SLKKey("hfoo"), 0, 0);

    armor_panel_expect(unit, 2.0f, 1.5f, "2 |cff00ff00+1.5|r");
    armor_panel_expect(unit, 2.0f, 3.0f, "2 |cff00ff00+3|r");
    armor_panel_expect(unit, 2.0f, 1.23456f, "2 |cff00ff00+1.2|r");
    armor_panel_expect(unit, 2.0f, -1.87654f, "2 |cffff0000-1.9|r");
    armor_panel_expect(unit, 2.0f, 1.25f, "2 |cff00ff00+1.3|r");
    armor_panel_expect(unit, 2.0f, -1.25f, "2 |cffff0000-1.3|r");
    armor_panel_expect(unit, 2.0f, 1.98f, "2 |cff00ff00+2.0|r");
    armor_panel_expect(unit, 2.0f, -0.04f, "2 |cffff0000-0.0|r");
    armor_panel_expect(unit, 3.49f, 3.0f, "3 |cff00ff00+3|r");
    armor_panel_expect(unit, 2.0f, -4.0f, "2 |cffff0000-4|r");
}

#endif
