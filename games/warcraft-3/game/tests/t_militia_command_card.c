#ifdef BZ_TESTS
#include "t_utils.h"

static unitModification_t mcc_builds[] = {
    { .modID = MAKEFOURCC('u','b','u','i'), .type = mod_string, .data = "hhou" },
};
static unitData_t mcc_unit_types[] = {
    { .originalUnitID = MAKEFOURCC('h','p','e','a'), .numbeOfModifications = 1, .modifications = mcc_builds },
    { .originalUnitID = MAKEFOURCC('h','m','i','l'), .numbeOfModifications = 1, .modifications = mcc_builds },
};
static mapInfo_t mcc_map = { .num_originalUnits = 2, .originalUnits = mcc_unit_types };

static char const mcc_ability_rows[] =
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"levels\"\nC;X4;K\"DataA1\"\nC;X5;K\"DataB1\"\n"
    "C;Y2;X1;K\"Amil\"\nC;X2;K\"Amil\"\nC;X3;K1\nC;X4;K\"hpea\"\nC;X5;K\"hmil\"\n"
    "C;Y3;X1;K\"Ahrp\"\nC;X2;K\"Arep\"\nC;X3;K1\nE\n";
static char const mcc_config[] =
    "[Amil]\nArt=BTNCallToArms.blp\nButtonpos=1,2\nTip=Call to Arms\n"
    "Unart=BTNBacktoWork.blp\nUnbuttonpos=2,2\nUntip=Back to Work\n"
    "[Ahrp]\nArt=BTNRepair.blp\nButtonpos=1,1\n";

static void mcc_check(edict_t *unit, bool militia) {
    gameCommandButton_t buttons[12];
    uint8_t const count = G_GetCommandButtons(unit, buttons, sizeof(buttons) / sizeof(*buttons));
    bool repair = false, harvest = false, build = false, form = false;
    FOR_LOOP(i, count) {
        gameCommandButton_t const *button = buttons + i;
        repair |= !strcmp(button->command, "Ahrp");
        harvest |= !strcmp(button->command, "Ahar");
        build |= !strcmp(button->command, STR_CmdBuild);
        if (strcmp(button->command, "Amil")) continue;
        form = true;
        T_EQ(button->x, militia ? 2 : 1);
        T_EQ(button->y, 2);
        T_EQ(button->toggled, militia);
        T_ASSERT(!button->engaged); /* plain in 1.29.2 (#2430) */
        T_ASSERT(!button->disabled);
    }
    T_ASSERT(form);
    T_EQ(repair, !militia);
    T_EQ(harvest, !militia);
    T_EQ(build, !militia);
}

TEST(wc3_militia_command_card, keeps_back_to_work_and_leaves_peasant_actions_to_peasants) {
    static UnitAbilities_t const abilities = { .abilList = "Ahar,Amil,Ahrp" };
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(mcc_ability_rows), *old = G_SetSLKRows("AbilityData", rows);
    G_SetMapUnitOverrides(&mcc_map);
    T_ASSERT(G_TestPushAbilityConfig(mcc_config));
    edict_t *militia = alloc_test_unit(FS_SLKKey("hmil"), 0, 0);
    edict_t *peasant = alloc_test_unit(FS_SLKKey("hpea"), 0, 0);
    militia->s.player = peasant->s.player = G_GetPlayerEntityByNumber(0)->client->ps.number;
    militia->data.UnitAbilities = peasant->data.UnitAbilities = &abilities;
    mcc_check(militia, true);
    mcc_check(peasant, false);

    G_TestPopAbilityConfig();
    reset_entities();
    G_SetMapUnitOverrides(NULL);
    free_slk_rows(G_SetSLKRows("AbilityData", old));
    free_slk_rows(old);
}
#endif
