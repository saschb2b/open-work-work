#ifdef BZ_TESTS
#include "t_utils.h"
#include "../g_save.h"
#include "../script/jass_item_text.h"

static char const item_text_test_slk[] =
    "ID;PWXL;N;E\nB;X3;Y3;D0\n"
    "C;X1;Y1;K\"itemID\"\nC;X2;K\"comment\"\nC;X3;K\"file\"\n"
    "C;X1;Y2;K\"ratc\"\nC;X2;K\"Claws\"\n"
    "C;X3;K\"Objects\\InventoryItems\\TreasureChest\\treasurechest.mdl\"\n"
    "C;X1;Y3;K\"bspd\"\nC;X2;K\"Boots\"\n"
    "C;X3;K\"Objects\\InventoryItems\\TreasureChest\\treasurechest.mdl\"\nE\n";

static char const item_text_test_profiles[] =
    "[ratc]\nName=Claws\nDescription=\"Stock description\"\nTip=\"Stock tip\"\n"
    "Ubertip=\"Stock, extended\"\nArt=StockIcon.blp\n"
    "[bspd]\nName=Boots\nDescription=Boots description\nTip=Boots tip\nUbertip=Boots extended\nArt=BootsIcon.blp\n";

#define ITEM_TEXT_CHECK_FUNCTION \
    "function CheckText takes item it, string n, string d, string t, string e, string a returns nothing\n" \
    "  call BJassAssert(it != null, \"item exists\")\n" \
    "  call BJassAssert(GetItemName(it) == n, \"item name\")\n" \
    "  call BJassAssert(BlzGetItemDescription(it) == d, \"item description\")\n" \
    "  call BJassAssert(BlzGetItemTooltip(it) == t, \"item tooltip\")\n" \
    "  call BJassAssert(BlzGetItemExtendedTooltip(it) == e, \"item extended tooltip\")\n" \
    "  call BJassAssert(BlzGetItemIconPath(it) == a, \"item icon\")\n" \
    "endfunction\n"

#define ITEM_TEXT_SET_FUNCTION \
    "function SetText takes item it, string n, string d, string t, string e, string a returns nothing\n" \
    "  call BlzSetItemName(it, n)\n" \
    "  call BlzSetItemDescription(it, d)\n" \
    "  call BlzSetItemTooltip(it, t)\n" \
    "  call BlzSetItemExtendedTooltip(it, e)\n" \
    "  call BlzSetItemIconPath(it, a)\n" \
    "endfunction\n"

TEST(wc3_jass_item_type_text, overrides_follow_the_type_and_explicit_empty_is_a_value) {
    slkTestData_t *rows = parse_slk_string(item_text_test_slk);
    slkTestData_t *old = G_SetSLKRows("ItemData", rows);
    bool const profile = G_TestPushAbilityConfig(item_text_test_profiles);
    T_ASSERT(profile);
    if (profile) {
        T_ASSERT(run_test_jass_reforged(
            ITEM_TEXT_CHECK_FUNCTION ITEM_TEXT_SET_FUNCTION
            "function main takes nothing returns nothing\n"
            "  local item a = CreateItem('ratc', 32.0, 0.0)\n"
            "  local item b = CreateItem('ratc', 64.0, 0.0)\n"
            "  local item boots = CreateItem('bspd', 96.0, 0.0)\n"
            "  local item replacement\n"
            "  call CheckText(a, \"Claws\", \"Stock description\", \"Stock tip\", \"Stock, extended\", \"StockIcon.blp\")\n"
            "  call SetText(a, \"NewName\", \"NewDesc\", \"NewTip\", \"NewExt\", \"NewIcon.blp\")\n"
            "  call CheckText(b, \"NewName\", \"NewDesc\", \"NewTip\", \"NewExt\", \"NewIcon.blp\")\n"
            "  call RemoveItem(a)\n"
            "  set replacement = CreateItem('ratc', 32.0, 0.0)\n"
            "  call CheckText(replacement, \"NewName\", \"NewDesc\", \"NewTip\", \"NewExt\", \"NewIcon.blp\")\n"
            "  call SetText(b, \"\", \"\", \"\", \"\", \"\")\n"
            "  call CheckText(replacement, \"\", \"\", \"\", \"\", \"\")\n"
            "  call CheckText(boots, \"Boots\", \"Boots description\", \"Boots tip\", \"Boots extended\", \"BootsIcon.blp\")\n"
            "endfunction\n"));
        G_TestPopAbilityConfig();
    }
    G_SetSLKRows("ItemData", old);
    free_slk_rows(rows);
}

TEST(wc3_jass_item_type_text, reload_restores_profile_and_allows_text_set_by_the_load_handler) {
    slkTestData_t *rows = parse_slk_string(item_text_test_slk);
    slkTestData_t *old = G_SetSLKRows("ItemData", rows);
    bool const profile = G_TestPushAbilityConfig(item_text_test_profiles);
    cstring_t const path = Test_TempPath("wc3-jass-item-type-text.sav");
    T_ASSERT(profile);
    if (profile) {
        bool const ready = run_test_jass_reforged(
            "globals\n"
            "  item claws = null\n"
            "endglobals\n"
            ITEM_TEXT_CHECK_FUNCTION
            "function onLoad takes nothing returns nothing\n"
            "  call CheckText(claws, \"Claws\", \"Stock description\", \"Stock tip\", \"Stock, extended\", \"StockIcon.blp\")\n"
            "  call BlzSetItemTooltip(claws, \"After load\")\n"
            "endfunction\n"
            "function main takes nothing returns nothing\n"
            "  local trigger loadTrigger = CreateTrigger()\n"
            "  set claws = CreateItem('ratc', 64.0, 0.0)\n"
            "  call CheckText(claws, \"Claws\", \"Stock description\", \"Stock tip\", \"Stock, extended\", \"StockIcon.blp\")\n"
            "  call BlzSetItemDescription(claws, \"\")\n"
            "  call BlzSetItemTooltip(claws, \"Saved tooltip\")\n"
            "  call TriggerRegisterGameEvent(loadTrigger, EVENT_GAME_LOADED)\n"
            "  call TriggerAddAction(loadTrigger, function onLoad)\n"
            "endfunction\n"
            "function mutate takes nothing returns nothing\n"
            "  call BlzSetItemDescription(claws, \"Changed after saving\")\n"
            "endfunction\n"
            "function checkLoad takes nothing returns nothing\n"
            "  call BJassAssert(BlzGetItemTooltip(claws) == \"After load\", \"load handler set fresh text\")\n"
            "endfunction\n");
        T_ASSERT(ready);
        if (ready) {
            T_ASSERT(WriteGame(path));
            jass_callbyname(level.vm, "mutate", false);
            T_ASSERT(ReadGame(path));
            T_ASSERT(G_Checkpoint(GAME_CHECKPOINT_USER_RESTORED, path));
            jass_callbyname(level.vm, "checkLoad", false);
            T_ASSERT(!jass_rterror_pending(level.vm));
        }
        G_TestPopAbilityConfig();
    }
    G_SetSLKRows("ItemData", old);
    free_slk_rows(rows);
}

TEST(wc3_jass_item_type_text, inventory_uses_type_text_and_authored_defaults_after_reset) {
    static UnitAbilities_t const pack = { .abilList = "AInv", .heroAbilList = "" };
    uint32_t const type = FS_SLKKey("ratc");
    slkTestData_t *rows = parse_slk_string(item_text_test_slk);
    slkTestData_t *old = G_SetSLKRows("ItemData", rows);
    bool const profile = G_TestPushAbilityConfig(item_text_test_profiles);
    T_ASSERT(profile);
    if (profile) {
        gameInventoryItem_t text;
        setup_test_world();
        edict_t *hero = alloc_test_unit(FS_SLKKey("Hpal"), 0, 0);
        hero->data.UnitAbilities = &pack;
        hero->svflags |= SVF_MONSTER;
        edict_t *item = SP_SpawnAtLocation(type, 0, &MAKE(vec2_t, 64.0f, 0.0f));
        bool const carried = item && G_AddItemToSlot(hero, item, 0);
        T_ASSERT(carried);
        if (carried) {
            T_ASSERT(G_BuildInventoryItem(hero, item, 0, &text));
            T_STREQ(text.tooltip, "Claws");
            T_STREQ(text.ubertip, "Stock, extended");
            T_STREQ(text.art, "StockIcon.blp");
            G_SetItemTextOverride(type, ITEM_TEXT_NAME, "Inventory name");
            G_SetItemTextOverride(type, ITEM_TEXT_EXTENDED, "Inventory extended tooltip");
            G_SetItemTextOverride(type, ITEM_TEXT_ICON, "InventoryIcon.blp");
            T_ASSERT(G_BuildInventoryItem(hero, item, 0, &text));
            T_STREQ(text.tooltip, "Inventory name");
            T_STREQ(text.ubertip, "Inventory extended tooltip");
            T_STREQ(text.art, "InventoryIcon.blp");
            G_SetItemTextOverride(type, ITEM_TEXT_NAME, "");
            G_SetItemTextOverride(type, ITEM_TEXT_EXTENDED, "");
            G_SetItemTextOverride(type, ITEM_TEXT_ICON, "");
            T_ASSERT(G_BuildInventoryItem(hero, item, 0, &text));
            T_STREQ(text.tooltip, "");
            T_STREQ(text.ubertip, "");
            T_STREQ(text.art, "");
            G_ClearItemTextOverrides();
            T_ASSERT(G_BuildInventoryItem(hero, item, 0, &text));
            T_STREQ(text.tooltip, "Claws");
            T_STREQ(text.ubertip, "Stock, extended");
            T_STREQ(text.art, "StockIcon.blp");
        }
        G_TestPopAbilityConfig();
    }
    G_SetSLKRows("ItemData", old);
    free_slk_rows(rows);
}

#undef ITEM_TEXT_CHECK_FUNCTION
#undef ITEM_TEXT_SET_FUNCTION
#endif
