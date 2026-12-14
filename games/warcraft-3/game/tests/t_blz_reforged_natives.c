#ifdef BZ_TESTS
/* Reforged-era ability/item/weapon/frame natives and ReforgedBlizzard.j wrappers
 * exercised by modern custom maps (e.g. Tower Survivors v3.3):
 * - UNIT_WEAPON_RF_ATTACK_PROJECTILE_SPEED ('ua1z')
 * - BlzGetAbilityPosX / BlzGetAbilityPosY
 * - BlzGetAbilityExtendedTooltip / BlzSetAbilityExtendedTooltip
 * - BlzGetAbilityIntegerLevelField / BlzSetAbilityIntegerLevelField / BlzSetAbility*LevelFieldBJ
 * - BlzGetItemAbility / BlzGetItemExtendedTooltip / BlzSetItemExtendedTooltip
 * - BlzFrameClick / BlzFrameGetWidth / BlzFrameGetHeight */
#include "test.h"
#include "t_utils.h"
#include "../skills/s_skills.h"

bool run_test_jass_reforged(cstring_t src);
void reset_entities(void);
void setup_test_world(void);
slkTestData_t *parse_slk_string(char const *text);
void free_slk_rows(slkTestData_t *rows);

TEST(wc3_blz_reforged_natives, weapon_projectile_speed_ability_item_and_frame_natives) {
    static char const ab_slk[] =
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"Cost1\"\nC;Y1;X5;K\"DataA1\"\n"
        "C;Y2;X1;K\"A0DX\"\nC;Y2;X2;K\"AIde\"\nC;Y2;X3;K1\nC;Y2;X4;K25\nC;Y2;X5;K7\nE\n";
    static char const it_slk[] =
        "ID;PWXL;N;E\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"abilList\"\nC;Y1;X4;K\"droppable\"\nC;Y1;X5;K\"usable\"\n"
        "C;Y2;X1;K\"I000\"\nC;Y2;X2;K\"Objects\\InventoryItems\\TreasureChest\\treasurechest.mdx\"\nC;Y2;X3;K\"A0DX\"\nC;Y2;X4;K1\nC;Y2;X5;K0\nE\n";
    slkTestData_t *ab_rows = parse_slk_string(ab_slk);
    slkTestData_t *it_rows = parse_slk_string(it_slk);
    slkTestData_t *old_ab = G_SetSLKRows("AbilityData", ab_rows);
    slkTestData_t *old_it = G_SetSLKRows("ItemData", it_rows);
    edict_t *archer = NULL;

    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  local item it = CreateItem('I000', 32.0, 0.0)\n"
        "  local ability ab_item = null\n"
        "  local ability ab_miss = null\n"
        "  local ability ab_unit = null\n"
        "  call UnitAddAbility(u, 'A0DX')\n"
        "  set ab_unit = BlzGetUnitAbility(u, 'A0DX')\n"
        "  call BJassAssert(ab_unit != null, \"BlzGetUnitAbility found A0DX\")\n"
        "  call BJassAssert(BlzGetAbilityIntegerLevelField(ab_unit, ABILITY_ILF_MANA_COST, 0) == 25, \"BlzGetAbilityIntegerLevelField amcs\")\n"
        "  call BlzSetAbilityIntegerLevelFieldBJ(ab_unit, ABILITY_ILF_MANA_COST, 0, 10)\n"
        "  call BlzSetAbilityRealLevelFieldBJ(ab_unit, ABILITY_RLF_COOLDOWN, 0, 5.0)\n"
        "  set ab_item = BlzGetItemAbility(it, 'A0DX')\n"
        "  set ab_miss = BlzGetItemAbility(it, 'A0ZZ')\n"
        "  call BJassAssert(ab_item != null, \"BlzGetItemAbility found A0DX on I000\")\n"
        "  call BJassAssert(ab_miss == null, \"BlzGetItemAbility null for absent ability\")\n"
        "  call BlzSetUnitWeaponRealFieldBJ(u, UNIT_WEAPON_RF_ATTACK_PROJECTILE_SPEED, 0, 1450.0)\n"
        "  call BJassAssert(BlzGetUnitWeaponRealField(u, UNIT_WEAPON_RF_ATTACK_PROJECTILE_SPEED, 0) == 1450.0, \"ua1z read back\")\n"
        "  call BJassAssert(BlzGetAbilityPosX('AHhb') >= 0 and BlzGetAbilityPosY('AHhb') >= 0, \"BlzGetAbilityPosX/Y\")\n"
        "  call BlzSetAbilityExtendedTooltip('A0DX', \"test\", 0)\n"
        "  call BJassAssert(BlzGetAbilityExtendedTooltip('A0DX', 0) != null, \"BlzGetAbilityExtendedTooltip\")\n"
        "  call BlzSetItemExtendedTooltip(it, \"custom item tip\")\n"
        "  call BJassAssert(BlzGetItemExtendedTooltip(it) != null, \"BlzGetItemExtendedTooltip\")\n"
        "  call BlzFrameClick(BlzGetFrameByName(\"UpperButtonBarQuestsButton\", 0))\n"
        "  call BJassAssert(BlzFrameGetWidth(BlzGetFrameByName(\"ConsoleUIBackdrop\", 0)) == 0.0, \"BlzFrameGetWidth stub\")\n"
        "  call BJassAssert(BlzFrameGetHeight(BlzGetFrameByName(\"ConsoleUIBackdrop\", 0)) == 0.0, \"BlzFrameGetHeight stub\")\n"
        "endfunction\n"));
    T_ASSERT(!jass_rterror_pending(level.vm));
    FOR_LOOP(i, globals.num_edicts) {
        if (globals.edicts[i].inuse && globals.edicts[i].class_id == MAKEFOURCC('h','f','o','o')) {
            archer = globals.edicts + i;
            break;
        }
    }
    T_NOT_NULL(archer);
    if (archer) T_FEQ(archer->unit_state->attack1.projectile.speed, 1450.0f, 0.01f);

    G_SetSLKRows("ItemData", old_it); free_slk_rows(it_rows);
    G_SetSLKRows("AbilityData", old_ab); free_slk_rows(ab_rows);
}
#endif
