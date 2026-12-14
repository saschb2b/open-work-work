#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);

/* Imbued Masonry (Rhac) and Glyph of Fortification (Rgfo) as 1.29.2's UpgradeData has them: rarm with no numbers
 * (the unit's defUp counts) and rhpo, the hit point percent of the unit type's own hit points. Rhp9 is a non-stock
 * rhpo row in the first effect slot, so the test cannot pass on the stock 0.1 and 0.2. */
static const char upgrade_hp_slk[] =
    "ID;PWXL;N;E\n"
    "B;X9;Y4;D0\n"
    "C;X1;Y1;K\"upgradeid\"\n"
    "C;X2;K\"maxlevel\"\n"
    "C;X3;K\"effect1\"\n"
    "C;X4;K\"base1\"\n"
    "C;X5;K\"mod1\"\n"
    "C;X6;K\"effect2\"\n"
    "C;X7;K\"base2\"\n"
    "C;X8;K\"mod2\"\n"
    "C;X9;K\"used\"\n"
    "C;X1;Y2;K\"Rhac\"\n"
    "C;X2;K3\n"
    "C;X3;K\"rarm\"\n"
    "C;X6;K\"rhpo\"\n"
    "C;X7;K0.1\n"
    "C;X8;K0.1\n"
    "C;X9;K1\n"
    "C;X1;Y3;K\"Rgfo\"\n"
    "C;X2;K3\n"
    "C;X3;K\"rarm\"\n"
    "C;X6;K\"rhpo\"\n"
    "C;X7;K0.2\n"
    "C;X8;K0.2\n"
    "C;X9;K1\n"
    "C;X1;Y4;K\"Rhp9\"\n"
    "C;X2;K2\n"
    "C;X3;K\"rhpo\"\n"
    "C;X4;K0.25\n"
    "C;X5;K0.05\n"
    "C;X9;K1\n"
    "E\n";

/* X Hero Siege 3.12's castle: an hcas with 10000 hit points and 20 armor whose owner the script gives Imbued Masonry
 * and Glyph of Fortification at level 3. In 1.29.2 it has 19000 hit points and 26 armor. */
TEST(wc3_upgrade_hit_points, masonry_and_glyph_raise_a_building_by_its_own_hit_points) {
    gameClient_t *owner = &game.clients[0];
    UnitBalance_t balance = { .upgrades = "Rhac,Rgfo", .maxHealth = 10000.0f, .armorPerUpgrade = 1.0f };
    slkTestData_t *rows = parse_slk_string(upgrade_hp_slk);
    slkTestData_t *old = G_SetSLKRows("UpgradeData", rows);
    edict_t *castle, *later;

    reset_entities(); setup_test_world();
    owner->ps.number = 0;
    memset(owner->tech, 0, sizeof(owner->tech));
    castle = alloc_test_unit(MAKEFOURCC('h','c','a','s'), 0, 0);
    castle->s.player = 0;
    castle->data.UnitBalance = &balance;
    castle->health.value = castle->health.max_value = 10000.0f;
    castle->unit_state->armor_value = 20.0f;

    G_SetPlayerTechResearched(owner, MAKEFOURCC('R','h','a','c'), 3);
    T_FEQ(castle->health.max_value, 13000.0f, 0.01f);
    T_FEQ(castle->health.value, 13000.0f, 0.01f);
    T_FEQ(castle->unit_state->armor_value, 23.0f, 0.001f);
    G_SetPlayerTechResearched(owner, MAKEFOURCC('R','g','f','o'), 3);
    T_FEQ(castle->health.max_value, 19000.0f, 0.01f);
    T_FEQ(castle->unit_state->armor_value, 26.0f, 0.001f);
    G_SetPlayerTechResearched(owner, MAKEFOURCC('R','g','f','o'), 1);
    T_FEQ(castle->health.max_value, 15000.0f, 0.01f);

    /* A building placed later takes the researched levels when it enters, keeping its life fraction. */
    later = alloc_test_unit(MAKEFOURCC('h','c','a','s'), 512, 0);
    later->s.player = 0;
    later->data.UnitBalance = &balance;
    later->health.max_value = 10000.0f;
    later->health.value = 5000.0f;
    G_ApplyPlayerUpgradesToUnit(later);
    T_FEQ(later->health.max_value, 15000.0f, 0.01f);
    T_FEQ(later->health.value, 7500.0f, 0.01f);

    G_SetPlayerTechResearched(owner, MAKEFOURCC('R','h','a','c'), 0);
    G_SetPlayerTechResearched(owner, MAKEFOURCC('R','g','f','o'), 0);
    T_FEQ(castle->health.max_value, 10000.0f, 0.01f);
    T_FEQ(castle->unit_state->armor_value, 20.0f, 0.001f);
    T_FEQ(castle->unit_state->permanent_health_bonus, 0.0f, 0.01f);
    G_SetSLKRows("UpgradeData", old);
    free_slk_rows(rows);
}

/* rhpo is a share of the type's authored hit points, base + mod per level after the first, never of the current
 * maximum, which other bonuses may already have raised. */
TEST(wc3_upgrade_hit_points, percent_is_of_the_authored_hit_points_not_the_current_maximum) {
    gameClient_t *owner = &game.clients[0];
    UnitBalance_t balance = { .upgrades = "Rhp9", .maxHealth = 480.0f };
    slkTestData_t *rows = parse_slk_string(upgrade_hp_slk);
    slkTestData_t *old = G_SetSLKRows("UpgradeData", rows);
    edict_t *unit;

    reset_entities(); setup_test_world();
    owner->ps.number = 0;
    memset(owner->tech, 0, sizeof(owner->tech));
    unit = alloc_test_unit(MAKEFOURCC('h','v','l','t'), 0, 0);
    unit->s.player = 0;
    unit->data.UnitBalance = &balance;
    unit->health.value = unit->health.max_value = 600.0f; /* 120 from another bonus */
    G_SetPlayerTechResearched(owner, MAKEFOURCC('R','h','p','9'), 1);
    T_FEQ(unit->health.max_value, 720.0f, 0.01f); /* 480 * 0.25 */
    G_SetPlayerTechResearched(owner, MAKEFOURCC('R','h','p','9'), 2);
    T_FEQ(unit->health.max_value, 744.0f, 0.01f); /* 480 * 0.30 */
    G_SetPlayerTechResearched(owner, MAKEFOURCC('R','h','p','9'), 0);
    T_FEQ(unit->health.max_value, 600.0f, 0.01f);
    G_SetSLKRows("UpgradeData", old);
    free_slk_rows(rows);
}
#endif
