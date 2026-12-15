#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_jass_blz_text_boundaries, empty_and_null_unit_names_keep_the_rename) {
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  local unit other = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  local string original = GetUnitName(other)\n"
        "  call BlzSetUnitName(u, \"Renamed\")\n"
        "  call BJassAssert(GetUnitName(u) == \"Renamed\", \"nonempty rename works\")\n"
        "  call BlzSetUnitName(u, \"\")\n"
        "  call BJassAssert(GetUnitName(u) == \"Renamed\", \"empty is ignored\")\n"
        "  call BlzSetUnitName(u, null)\n"
        "  call BJassAssert(GetUnitName(u) == \"Renamed\", \"null is ignored\")\n"
        "  call BJassAssert(GetUnitName(other) == original, \"another unit is unchanged\")\n"
        "endfunction\n"));
}

TEST(wc3_jass_blz_text_boundaries, short_tooltips_supply_the_missing_text) {
    bool const profile = G_TestPushAbilityConfig("[AHbz]\nTip=\"Blizzard I\",\"Blizzard II\"\n");
    T_ASSERT(profile);
    if (!profile) return;
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(BlzGetAbilityTooltip('AHbz', 2) == \"Blizzard II\", \"existing level text\")\n"
        "  call BJassAssert(BlzGetAbilityTooltip('XXXX', 1) == \"Tool tip missing!\", \"unknown ability\")\n"
        "  call BJassAssert(BlzGetAbilityActivatedTooltip('AHbz', 1) == \"Tool tip missing!\", \"missing activated tip\")\n"
        "endfunction\n"));
    G_TestPopAbilityConfig();
}

TEST(wc3_jass_blz_text_boundaries, missing_activated_extended_text_is_null) {
    bool const profile = G_TestPushAbilityConfig("[AEim]\nUnubertip=\"\"\n");
    T_ASSERT(profile);
    if (!profile) return;
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(BlzGetAbilityActivatedExtendedTooltip('AHbz', 1) == null, \"missing is null\")\n"
        "  call BJassAssert(BlzGetAbilityActivatedExtendedTooltip('AEim', 1) == \"\", \"authored empty is a string\")\n"
        "  call BJassAssert(BlzGetAbilityResearchTooltip('XXXX', 1) == \"Tool tip missing!\", \"missing research tip\")\n"
        "endfunction\n"));
    G_TestPopAbilityConfig();
}

TEST(wc3_jass_blz_text_boundaries, item_name_reads_localized_profile_before_slk) {
    slkTestData_t *items = parse_slk_string(
        "ID;PWXL;N;E\nB;X3;Y2;D0\n"
        "C;X1;Y1;K\"itemID\"\nC;X2;K\"comment\"\nC;X3;K\"file\"\n"
        "C;X1;Y2;K\"ratc\"\nC;X2;K\"English SLK comment\"\nC;X3;K\"Objects\\InventoryItems\\TreasureChest\\treasurechest.mdl\"\nE\n");
    slkTestData_t *old_items = G_SetSLKRows("ItemData", items);
    bool const profile = G_TestPushAbilityConfig("[ratc]\nName=Lokalisierte Testklauen\nUbertip=\"Text, mit Komma.\"\n");
    T_ASSERT(profile);
    if (profile) {
        T_ASSERT(run_test_jass_reforged(
            "function main takes nothing returns nothing\n"
            "  local item it = CreateItem('ratc', 0.0, 0.0)\n"
            "  call BJassAssert(it != null, \"fixture item exists\")\n"
            "  call BJassAssert(GetItemName(it) == \"Lokalisierte Testklauen\", \"localized item name\")\n"
            "endfunction\n"));
        T_ASSERT(run_test_jass_reforged(
            "function main takes nothing returns nothing\n"
            "  local item it = CreateItem('ratc', 0.0, 0.0)\n"
            "  call BJassAssert(it != null, \"fixture item exists\")\n"
            "  call BJassAssert(BlzGetItemExtendedTooltip(it) == \"Text, mit Komma.\", \"strip the outer quotes\")\n"
            "endfunction\n"));
        G_TestPopAbilityConfig();
    }
    G_SetSLKRows("ItemData", old_items);
    free_slk_rows(items);
}

TEST(wc3_jass_blz_text_boundaries, decrement_ignores_negative_levels_and_still_clamps_at_zero) {
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local player p = Player(0)\n"
        "  call SetPlayerTechResearched(p, 'Rhme', 1)\n"
        "  call BJassAssert(GetPlayerTechCount(p, 'Rhme', true) == 1, \"initial level\")\n"
        "  call BlzDecPlayerTechResearched(p, 'Rhme', 5)\n"
        "  call BJassAssert(GetPlayerTechCount(p, 'Rhme', true) == 0, \"positive decrement clamps\")\n"
        "  call BlzDecPlayerTechResearched(p, 'Rhme', -2)\n"
        "  call BJassAssert(GetPlayerTechCount(p, 'Rhme', true) == 0, \"negative decrement is ignored\")\n"
        "endfunction\n"));
}
#endif
