#ifdef BZ_TESTS
#include "t_utils.h"

static unitModification_t uhc_research[] = {
    { .modID = MAKEFOURCC('u','r','e','s'), .type = mod_string, .data = "Rupm" },
};
static unitData_t uhc_profiles[] = {
    { .originalUnitID = MAKEFOURCC('u','n','p','l'), .numbeOfModifications = 1, .modifications = uhc_research },
    { .originalUnitID = MAKEFOURCC('u','n','p','1'), .numbeOfModifications = 1, .modifications = uhc_research },
    { .originalUnitID = MAKEFOURCC('u','n','p','2'), .numbeOfModifications = 1, .modifications = uhc_research },
};
static mapInfo_t uhc_map = { .num_originalUnits = 3, .originalUnits = uhc_profiles };

static void uhc_check(edict_t *building, bool manual_weapon_commands, bool backpack) {
    gameCommandButton_t buttons[12];
    uint8_t const count = G_GetCommandButtons(building, buttons, sizeof(buttons) / sizeof(*buttons));
    bool stop = false, attack = false, research = false;
    FOR_LOOP(i, count) {
        gameCommandButton_t const *button = buttons + i;
        stop |= !strcmp(button->command, STR_CmdStop);
        attack |= !strcmp(button->command, STR_CmdAttack);
        if (strcmp(button->command, "Rupm")) continue;
        research = true;
        T_EQ(button->x, 3);
        T_EQ(button->y, 0);
        T_ASSERT(button->research);
        T_ASSERT(button->disabled);
    }
    T_EQ(stop, manual_weapon_commands);
    T_EQ(attack, manual_weapon_commands);
    T_EQ(research, backpack);
}

TEST(wc3_undead_hall_command_card, keeps_backpack_in_its_slot_and_leaves_weapons_enabled) {
    static UnitBalance_t const stationary = { .isBuilding = 1 };
    static UnitWeapons_t const armed = { .attacksEnabled = 1, .attack1 = { .damageDice = 1 } };
    static UnitWeapons_t const unarmed = { 0 };
    static cstring_t const unit_types[] = { "unpl", "unp1", "unp2", "hgtw" };
    reset_entities();
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(
        "C;Y1;X1;K\"upgradeid\"\nC;X2;K\"maxlevel\"\nC;Y2;X1;K\"Rupm\"\nC;X2;K1\nE\n");
    slkTestData_t *old = G_SetSLKRows("UpgradeData", rows);
    G_SetMapUnitOverrides(&uhc_map);
    T_ASSERT(G_TestPushAbilityConfig(
        "[Rupm]\nArt=BTNBackpack.blp\nButtonpos=3,0\nRequires=utom\nTip=Research Backpack\n"
        "[CmdStop]\nButtonpos=1,0\n[CmdAttack]\nButtonpos=3,0\n"));
    gameClient_t *owner = G_GetPlayerEntityByNumber(0)->client;
    G_SetPlayerTechResearched(owner, FS_SLKKey("Rupm"), 0);
    FOR_LOOP(i, sizeof(unit_types) / sizeof(*unit_types)) {
        bool const has_weapon = strcmp(unit_types[i], "unpl") != 0;
        bool const guard_tower = !strcmp(unit_types[i], "hgtw");
        edict_t *building = alloc_test_unit(FS_SLKKey(unit_types[i]), 0, 0);
        building->s.player = owner->ps.number;
        building->s.flags |= EF_BUILDING;
        building->data.UnitBalance = &stationary;
        building->data.UnitWeapons = has_weapon ? &armed : &unarmed;
        building->unit_state->attack1.type = has_weapon ? ATK_PIERCE : ATK_NONE;
        uhc_check(building, guard_tower, !guard_tower);
        T_EQ(S_UnitAttackSlotEnabled(building, 0), has_weapon);
    }

    G_TestPopAbilityConfig();
    reset_entities();
    G_SetMapUnitOverrides(NULL);
    free_slk_rows(G_SetSLKRows("UpgradeData", old));
    free_slk_rows(old);
}
#endif
