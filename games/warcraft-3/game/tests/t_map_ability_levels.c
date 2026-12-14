#ifdef BZ_TESTS
/*
 * t_map_ability_levels.c - the values of a level a map adds to a stock ability with alev (#1460).
 *
 * 1.29.2 reads levels 1 to 4 from the row's own AbilityData.slk columns, an empty column included, and repeats the
 * fourth column from level 5 up. Footman Frenzy v5.0 AI raises Summon Lava Spawn (ANlm, levels 3, a stock fourth
 * column of Cool4 35 and Dur4 60) to six: its levels 4 to 6 had a 35 s cooldown (ffl.j, Footman Frenzy's own object
 * data); Death Coil (creep) (ACdc, levels 1) raised to four cast at levels 2 to 4 with no mana, no cooldown and no
 * damage (lvl.j). The engine repeated the base's last level.
 */
#include "t_utils.h"

#define MAL_LAVA MAKEFOURCC('A', 'N', 'l', 'm')
#define MAL_COIL MAKEFOURCC('A', 'C', 'd', 'c')

/* The two rows as 1.29.2's AbilityData.slk has them: ANlm with its fourth column, ACdc with columns 2 to 4 empty. */
static char const mal_abilities[] =
    "ID;PWXL;N;E\nB;X22;Y3;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"Cost1\"\nC;X5;K\"Cool1\"\nC;X6;K\"Dur1\"\n"
    "C;X7;K\"DataA1\"\nC;X8;K\"UnitID1\"\nC;X9;K\"Cost3\"\nC;X10;K\"Cool3\"\nC;X11;K\"Dur3\"\nC;X12;K\"DataA3\"\n"
    "C;X13;K\"UnitID3\"\nC;X14;K\"Cost4\"\nC;X15;K\"Cool4\"\nC;X16;K\"Dur4\"\nC;X17;K\"DataA4\"\nC;X18;K\"UnitID4\"\n"
    "C;X19;K\"Cost2\"\nC;X20;K\"Cool2\"\nC;X21;K\"Dur2\"\nC;X22;K\"UnitID2\"\n"
    "C;X1;Y2;K\"ANlm\"\nC;X2;K\"ANlm\"\nC;X3;K3\nC;X4;K150\nC;X5;K32\nC;X6;K70\nC;X7;K1\nC;X8;K\"nlv1\"\nC;X9;K150\n"
    "C;X10;K32\nC;X11;K70\nC;X12;K1\nC;X13;K\"nlv3\"\nC;X14;K150\nC;X15;K35\nC;X16;K60\nC;X17;K1\nC;X18;K\"nlv3\"\n"
    "C;X19;K150\nC;X20;K32\nC;X21;K70\nC;X22;K\"nlv2\"\n"
    "C;X1;Y3;K\"ACdc\"\nC;X2;K\"ACdc\"\nC;X3;K1\nC;X4;K75\nC;X5;K8\nC;X7;K100\n"
    "E\n";

/* Footman Frenzy's ANlm (six levels, Data B per level) and a map that raises ACdc to four levels and sets nothing. */
static unitModification_t mal_lava_mods[] = {
    { MAKEFOURCC('a','l','e','v'), mod_int, 0, 0, &(int32_t){ 6 } },
    { MAKEFOURCC('H','w','e','2'), mod_int, 5, 2, &(int32_t){ 5 } },
};
static unitModification_t mal_coil_mods[] = {
    { MAKEFOURCC('a','l','e','v'), mod_int, 0, 0, &(int32_t){ 4 } },
};
static unitData_t mal_changed[] = {
    { MAL_LAVA, 0, sizeof(mal_lava_mods) / sizeof(*mal_lava_mods), mal_lava_mods },
    { MAL_COIL, 0, sizeof(mal_coil_mods) / sizeof(*mal_coil_mods), mal_coil_mods },
};

TEST(wc3_map_ability_levels, levels_past_four_repeat_the_fourth_column) {
    slkTestData_t *rows = parse_slk_string(mal_abilities), *old = G_SetSLKRows("AbilityData", rows);
    mapInfo_t info = { .num_originalAbilities = 2, .originalAbilities = mal_changed };
    G_SetMapAbilityOverrides(&info);
    FOR_LOOP(i, 3) T_FEQ(S_SpellNumber(MAL_LAVA, ABILITY_NUMBER_COOLDOWN, i + 1), 32.0f, 0.001f);
    FOR_LOOP(i, 3) T_FEQ(S_SpellNumber(MAL_LAVA, ABILITY_NUMBER_COOLDOWN, i + 4), 35.0f, 0.001f);
    FOR_LOOP(i, 3) T_FEQ(S_SpellNumber(MAL_LAVA, ABILITY_NUMBER_DURATION, i + 4), 60.0f, 0.001f);
    FOR_LOOP(i, 3) T_EQ(S_SpellUnitId(MAL_LAVA, i + 4), MAKEFOURCC('n','l','v','3'));
    T_FEQ(S_SpellNumber(MAL_LAVA, ABILITY_NUMBER_COST, 6), 150.0f, 0.001f);
    T_FEQ(S_SpellData(MAL_LAVA, 5, 2), 5.0f, 0.001f); /* the map's own value at an added level still applies */
    G_SetMapAbilityOverrides(NULL);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

TEST(wc3_map_ability_levels, an_empty_column_stays_empty) {
    slkTestData_t *rows = parse_slk_string(mal_abilities), *old = G_SetSLKRows("AbilityData", rows);
    mapInfo_t info = { .num_originalAbilities = 2, .originalAbilities = mal_changed };
    G_SetMapAbilityOverrides(&info);
    T_FEQ(S_SpellNumber(MAL_COIL, ABILITY_NUMBER_COOLDOWN, 1), 8.0f, 0.001f);
    T_FEQ(S_SpellNumber(MAL_COIL, ABILITY_NUMBER_COST, 1), 75.0f, 0.001f);
    T_FEQ(S_SpellData(MAL_COIL, 1, 1), 100.0f, 0.001f);
    FOR_LOOP(i, 3) {
        T_FEQ(S_SpellNumber(MAL_COIL, ABILITY_NUMBER_COOLDOWN, i + 2), 0.0f, 0.001f);
        T_FEQ(S_SpellNumber(MAL_COIL, ABILITY_NUMBER_COST, i + 2), 0.0f, 0.001f);
        T_FEQ(S_SpellData(MAL_COIL, i + 2, 1), 0.0f, 0.001f);
    }
    G_SetMapAbilityOverrides(NULL);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}
#endif
