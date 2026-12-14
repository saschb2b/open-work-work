#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"

/* A map optimized into its own Units\UnitBalance.slk writes the editor's Hit Points, Mana Maximum and Armor into HP,
 * manaN and def (UnitMetaData.slk names them for uhpm, umpm and udef) and leaves realHP, realM and realdef, World
 * Editor's previews, at an older patch's stock values. Fight Of Characters3 9.1a's timed dummy h00H has HP 30,
 * realHP 420 and life regeneration -1: 1.29.2 removes it after 30 seconds, but units spawned with the preview, so
 * hundreds of them piled up beside the fountain. Stock rows of non-heroes carry equal columns. */

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

/* hfoo as Fight Of Characters3 writes its dummy: edited base columns beside stale previews and no realM. `Hxxx` is
 * a hero, whose own life comes from the base columns and its attributes (G_RecomputeHeroStats) and whose previews
 * stay as the table has them. */
static char const bbc_balance[] =
    "ID;PWXL;N;E\nB;X10;Y3;D0\n"
    "C;X1;Y1;K\"unitBalanceID\"\nC;X2;K\"HP\"\nC;X3;K\"realHP\"\nC;X4;K\"manaN\"\nC;X5;K\"realM\"\nC;X6;K\"def\"\n"
    "C;X7;K\"realdef\"\nC;X8;K\"STR\"\nC;X9;K\"AGI\"\nC;X10;K\"INT\"\n"
    "C;X1;Y2;K\"hfoo\"\nC;X2;K30\nC;X3;K420\nC;X4;K1000\nC;X6;K2\nC;X7;K5\n"
    "C;X1;Y3;K\"Hxxx\"\nC;X2;K100\nC;X3;K450\nC;X4;K0\nC;X5;K285\nC;X6;K0\nC;X7;K2.5\nC;X8;K14\nC;X9;K17\nC;X10;K19\n"
    "E\n";

TEST(wc3_balance_base_columns, non_heroes_spawn_with_the_base_columns_not_the_previews) {
    slkTestData_t *rows = parse_slk_string(bbc_balance), *old = G_SetSLKRows("UnitBalance", rows);
    UnitBalance_t const *hero = G_UnitBalance(MAKEFOURCC('H','x','x','x'));
    edict_t *unit;
    reset_entities();
    setup_test_world();
    unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    SP_SpawnUnit(unit);
    T_EQ(unit->health.max_value, 30.0f);
    T_EQ(unit->mana.max_value, 1000.0f);
    T_EQ(unit->data.UnitBalance->armor, 2.0f);
    T_EQ(hero->maxHealth, 450.0f);
    T_EQ(hero->maxMana, 285.0f);
    T_EQ(hero->armor, 2.5f);
    G_SetSLKRows("UnitBalance", old);
    free_slk_rows(rows);
}

#endif
