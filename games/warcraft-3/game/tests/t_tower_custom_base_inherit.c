#ifdef BZ_TESTS
/*
 * A tower copy keeps the sheet's life and abilities plus its own price even when
 * the map edits all three on the original (#2733, td-wave.j).
 */
#include "t_utils.h"

#define CBI_BASE MAKEFOURCC('h','g','t','w')
#define CBI_COPY MAKEFOURCC('h','0','T','1')

static char const cbi_balance[] =
    "ID;PWXL;N;E\nB;Y2;X5\n"
    "C;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"HP\"\nC;Y1;X3;K\"goldcost\"\nC;Y1;X4;K\"collision\"\nC;Y1;X5;K\"spd\"\n"
    "C;Y2;X1;K\"hgtw\"\nC;Y2;X2;K500\nC;Y2;X3;K70\nC;Y2;X4;K72\nC;Y2;X5;K270\nE\n";

static char const cbi_abils[] =
    "ID;PWXL;N;E\nB;Y2;X2\n"
    "C;Y1;X1;K\"unitAbilID\"\nC;Y1;X2;K\"abilList\"\n"
    "C;Y2;X1;K\"hgtw\"\nC;Y2;X2;K\"Adef\"\nE\n";

TEST(wc3_tower_custom_base_inherit, custom_unit_inherits_stock_tables_not_edited_original) {
    int32_t edited_hp = 3333, edited_gold = 17, copy_gold = 45, edited_spd = 180;
    float edited_col = 4.0f;
    unitModification_t orig_mods[] = {
        { .modID = MAKEFOURCC('u','h','p','m'), .type = mod_int, .data = &edited_hp },
        { .modID = MAKEFOURCC('u','g','o','l'), .type = mod_int, .data = &edited_gold },
        { .modID = MAKEFOURCC('u','c','o','l'), .type = mod_unreal, .data = &edited_col },
        { .modID = MAKEFOURCC('u','m','v','s'), .type = mod_int, .data = &edited_spd },
        { .modID = MAKEFOURCC('u','a','b','i'), .type = mod_string, .data = "Abds" },
    };
    unitModification_t copy_mods[] = {
        { .modID = MAKEFOURCC('u','g','o','l'), .type = mod_int, .data = &copy_gold },
    };
    unitData_t original = { .originalUnitID = CBI_BASE, .numbeOfModifications = 5, .modifications = orig_mods };
    unitData_t custom = { .originalUnitID = CBI_BASE, .newUnitID = CBI_COPY,
                          .numbeOfModifications = 1, .modifications = copy_mods };
    mapInfo_t info = { .num_originalUnits = 1, .originalUnits = &original,
                       .num_userCreatedUnits = 1, .userCreatedUnits = &custom };

    reset_entities();
    setup_test_world();
    slkTestData_t *bal = parse_slk_string(cbi_balance), *old_bal = G_SetSLKRows("UnitBalance", bal);
    slkTestData_t *abi = parse_slk_string(cbi_abils), *old_abi = G_SetSLKRows("UnitAbilities", abi);

    G_SetMapUnitOverrides(&info);
    T_FEQ(G_UnitBalance(CBI_BASE)->maxHealth, (float)edited_hp, 0.5f);
    T_FEQ(G_UnitBalance(CBI_BASE)->speed, (float)edited_spd, 0.5f);
    T_FEQ(G_UnitBalance(CBI_BASE)->collision, edited_col, 0.01f);
    T_EQ(G_UnitBalance(CBI_BASE)->goldCost, edited_gold);
    T_STREQ(G_UnitAbil(CBI_BASE)->abilList, "Abds");
    T_EQ(G_UnitBalance(CBI_COPY)->goldCost, copy_gold);
    T_FEQ(G_UnitBalance(CBI_COPY)->maxHealth, 500.0f, 0.5f);
    T_FEQ(G_UnitBalance(CBI_COPY)->collision, 72.0f, 0.5f);
    T_FEQ(G_UnitBalance(CBI_COPY)->speed, 270.0f, 0.5f);
    T_STREQ(G_UnitAbil(CBI_COPY)->abilList, "Adef");

    G_SetMapUnitOverrides(NULL);
    free_slk_rows(G_SetSLKRows("UnitAbilities", old_abi));
    free_slk_rows(G_SetSLKRows("UnitBalance", old_bal));
    free_slk_rows(old_abi);
    free_slk_rows(old_bal);
    free_slk_rows(abi);
    free_slk_rows(bal);
    reset_entities();
    setup_test_world();
}

#endif
