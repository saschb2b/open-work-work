#ifdef BZ_TESTS
#include "t_utils.h"

#define TWR_BASE MAKEFOURCC('h','g','t','w')
#define TWR_COPY MAKEFOURCC('h','0','0','T')
#define TWR_SIBLING MAKEFOURCC('h','0','0','S')

/* Wintermaul changes the Guard Tower to Chaos and separately builds a splash tower from the stock row.
 * The two attacks exercise both a dash in the sheet and a missing column, alongside authored zero. */
static char const twr_weapons[] =
    "ID;PWXL;N;EBB;Y2;X10\n"
    "C;Y1;X1;K\"unitWeapID\"\nC;Y1;X2;K\"weapsOn\"\nC;Y1;X3;K\"atkType1\"\nC;Y1;X4;K\"weapTp1\"\n"
    "C;Y1;X5;K\"Hfact1\"\nC;Y1;X6;K\"Qfact1\"\nC;Y1;X7;K\"Hfact2\"\nC;Y1;X8;K\"rangeN1\"\n"
    "C;Y1;X9;K\"targs1\"\nC;Y1;X10;K\"dmgplus1\"\n"
    "C;Y2;X1;K\"hgtw\"\nC;Y2;X2;K1\nC;Y2;X3;K\"pierce\"\nC;Y2;X4;K\"missile\"\n"
    "C;Y2;X5;K\"-\"\nC;Y2;X6;K\" - \"\nC;Y2;X7;K0\nC;Y2;X8;K640\nC;Y2;X9;K\"ground\"\nC;Y2;X10;K12\nE\n";

TEST(wc3_tower_weapon_rows, custom_weapons_start_from_the_unedited_sheet) {
    int32_t range = 750, power = 7;
    float half = 0.0f, quarter = 0.375f;
    unitModification_t stock[] = {
        { MAKEFOURCC('u','a','1','t'), mod_string, 0, 0, "chaos" },
        { MAKEFOURCC('u','a','1','r'), mod_int, 0, 0, &range },
    };
    unitModification_t tower[] = {
        { MAKEFOURCC('u','a','1','w'), mod_string, 0, 0, "msplash" },
        { MAKEFOURCC('u','a','1','b'), mod_int, 0, 0, &power },
    };
    unitModification_t sibling[] = {
        { MAKEFOURCC('u','h','d','1'), mod_real, 0, 0, &half },
        { MAKEFOURCC('u','q','d','1'), mod_real, 0, 0, &quarter },
    };
    unitData_t original = { TWR_BASE, 0, 2, stock };
    unitData_t custom[] = { { TWR_BASE, TWR_COPY, 2, tower }, { TWR_BASE, TWR_SIBLING, 2, sibling } };
    mapInfo_t info = { .num_originalUnits = 1, .originalUnits = &original,
                       .num_userCreatedUnits = 2, .userCreatedUnits = custom };
    reset_entities(); setup_test_world();
    slkTestData_t *rows = parse_slk_string(twr_weapons), *old = G_SetSLKRows("UnitWeapons", rows);
    G_SetMapUnitOverrides(&info);
    UnitWeapons_t const *base = G_UnitWeapons(TWR_BASE), *copy = G_UnitWeapons(TWR_COPY);
    UnitWeapons_t const *other = G_UnitWeapons(TWR_SIBLING);
    T_STREQ(base->attack1.attackType, "chaos");
    T_EQ(base->attack1.range, 750);
    T_STREQ(copy->attack1.attackType, "pierce");
    T_STREQ(copy->attack1.weaponType, "msplash");
    T_EQ(copy->attack1.range, 640);
    T_EQ(copy->attack1.damageBase, 7);
    T_FEQ(copy->attack1.factorMedium, 0.5f, 0.001f);
    T_FEQ(copy->attack1.factorSmall, 0.25f, 0.001f);
    T_FEQ(copy->attack2.factorMedium, 0.0f, 0.001f);
    T_FEQ(copy->attack2.factorSmall, 0.25f, 0.001f);
    T_FEQ(other->attack1.factorMedium, 0.0f, 0.001f);
    T_FEQ(other->attack1.factorSmall, quarter, 0.001f);
    G_SetMapUnitOverrides(NULL);
    T_STREQ(G_UnitWeapons(TWR_BASE)->attack1.attackType, "pierce");
    G_SetSLKRows("UnitWeapons", old);
    free_slk_rows(rows);
    reset_entities(); setup_test_world();
}
#endif
