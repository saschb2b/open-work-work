#ifdef BZ_TESTS
#include "t_utils.h"
#include "../units/stock.h"

static unsigned ssb_border_count;
static char ssb_number[16];

static int ssb_image(cstring_t name) {
    return name && strstr(name, "ShopBadge.blp") ? 27 : 1;
}

static void ssb_frame(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type != PF_UIFRAME || !frame) return;
    if (frame->flags.type == FT_TEXTURE && frame->tex.index == 27) {
        T_ASSERT(frame->flagsvalue & UIFLAG_TEXTURE_OVERLAY);
        ++ssb_border_count;
    }
    if (frame->flags.type == FT_TEXT) T_ASSERT(frame->flagsvalue & UIFLAG_TEXT_OVERLAY);
    if ((frame->flags.type == FT_STRING || frame->flags.type == FT_TEXT) &&
        frame->text && frame->text[0] >= '0' && frame->text[0] <= '9')
        snprintf(ssb_number, sizeof(ssb_number), "%s", frame->text);
}

static void ssb_check_number(gameCommandButton_t const *button, cstring_t number, bool framed) {
    ssb_border_count = 0;
    ssb_number[0] = '\0';
    UI_ResetFrameWriteList();
    ui_next_frame_number = 1;
    UI_WriteCommandButtonFrame(button);
    T_STREQ(ssb_number, number);
    T_EQ(ssb_border_count, framed);
}

static char const ssb_items[] =
    "C;Y1;X1;K\"itemID\"\nC;X2;K\"file\"\nC;X3;K\"goldcost\"\nC;X4;K\"stockMax\"\nC;X5;K\"stockStart\"\n"
    "C;Y2;X1;K\"spro\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K150\nC;X4;K2\nC;X5;K0\n"
    "C;Y3;X1;K\"bspd\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K250\nC;X4;K1\nC;X5;K120\nE\n";

static char const ssb_item_art[] = "[spro]\nArt=BTNPotion.blp\n[bspd]\nArt=BTNBoots.blp\n";

TEST(wc3_shop_stock_badges, item_availability_presents_stock_and_leaves_refusals_to_purchase) {
    static UnitProfile_t const profile = { .sellItems = "spro,bspd" };
    static UnitAbilities_t const shopper_abilities = { .abilList = "AInv" };
    static char const abilities[] =
        "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\n"
        "C;Y2;X1;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K6\nE\n";
    reset_entities();
    setup_test_world();
    T_ASSERT(G_TestPushAbilityConfig(ssb_item_art));
    slkTestData_t *items = parse_slk_string(ssb_items), *old_items = G_SetSLKRows("ItemData", items);
    slkTestData_t *rows = parse_slk_string(abilities), *old = G_SetSLKRows("AbilityData", rows);
    edict_t *clent = G_GetPlayerEntityByNumber(0);
    gameClient_t *client = clent->client;
    uint32_t const old_gold = client->ps.stats[PLAYERSTATE_RESOURCE_GOLD];
    gameCommandButton_t buttons[2];
    edict_t *merchant = alloc_test_unit(FS_SLKKey("ngme"), 0, 0);
    merchant->data.UnitProfile = &profile;
    merchant->s.player = PLAYER_NEUTRAL_PASSIVE;
    merchant->spawn_time = G_Time() - SHOP_OPEN_DELAY - 1;
    G_SetStockSlots(merchant, true, 11);
    shopItemButtonsParams_t query = { .client = client, .shop = merchant, .buttons = buttons, .max_buttons = 2 };

    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    T_EQ(G_GetShopItemButtons(&query), 2);
    T_ASSERT(buttons[0].disabled && buttons[1].disabled);
    T_EQ(buttons[0].number, 2);
    T_EQ(buttons[1].number, 0);

    edict_t *buyer = alloc_test_unit(FS_SLKKey("Hpal"), 32, 0);
    buyer->data.UnitAbilities = &shopper_abilities;
    buyer->s.player = client->ps.number;
    T_EQ(G_FindShopPatron(client, merchant), buyer);
    T_EQ(G_GetShopItemButtons(&query), 2);
    T_ASSERT(!buttons[0].disabled);
    T_ASSERT(!buttons[1].disabled);
    T_ASSERT(!G_ShopPurchaseItem(clent, merchant, FS_SLKKey("spro")));
    T_ASSERT(!G_ShopPurchaseItem(clent, merchant, FS_SLKKey("bspd")));
    T_EQ(G_GetStock(merchant)->items[0].current, 2);

    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
    FOR_LOOP(i, G_InventoryCapacity(buyer)) {
        edict_t *held = SP_SpawnAtLocation(FS_SLKKey("spro"), client->ps.number, &buyer->s.origin2);
        T_ASSERT(G_AddItemToSlot(buyer, held, i));
    }
    T_EQ(G_FindFreeInventorySlot(buyer), -1);
    T_EQ(G_GetShopItemButtons(&query), 2);
    T_ASSERT(!buttons[0].disabled);
    T_ASSERT(!G_ShopPurchaseItem(clent, merchant, FS_SLKKey("spro")));
    T_EQ(G_GetStock(merchant)->items[0].current, 2);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 1000);

    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = old_gold;
    reset_entities();
    G_TestPopAbilityConfig();
    free_slk_rows(G_SetSLKRows("AbilityData", old));
    free_slk_rows(old);
    free_slk_rows(G_SetSLKRows("ItemData", old_items));
    free_slk_rows(old_items);
}

TEST(wc3_shop_stock_badges, frames_positive_and_zero_item_and_unit_stock_without_changing_skill_points) {
    static UnitProfile_t const items_profile = { .sellItems = "spro,bspd" };
    static UnitProfile_t const units_profile = { .sellUnits = "hfoo,hpea" };
    static char const unit_balance[] =
        "C;Y1;X1;K\"unitBalanceID\"\nC;X2;K\"stockMax\"\nC;X3;K\"stockStart\"\n"
        "C;Y2;X1;K\"hfoo\"\nC;X2;K1\nC;X3;K0\n"
        "C;Y3;X1;K\"hpea\"\nC;X2;K1\nC;X3;K120\nE\n";
    static char const unit_ui[] =
        "C;Y1;X1;K\"unitUIID\"\nC;X2;K\"file\"\n"
        "C;Y2;X1;K\"hfoo\"\nC;X2;K\"Footman.mdx\"\n"
        "C;Y3;X1;K\"hpea\"\nC;X2;K\"Peasant.mdx\"\nE\n";
    static char const unit_art[] =
        "C;Y1;X1;K\"id\"\nC;X2;K\"Art\"\n"
        "C;Y2;X1;K\"hfoo\"\nC;X2;K\"BTNFootman.blp\"\n"
        "C;Y3;X1;K\"hpea\"\nC;X2;K\"BTNPeasant.blp\"\nE\n";
    reset_entities();
    setup_test_world();
    T_ASSERT(G_TestPushAbilityConfig(ssb_item_art));
    slkTestData_t *items = parse_slk_string(ssb_items), *old_items = G_SetSLKRows("ItemData", items);
    slkTestData_t *balance = parse_slk_string(unit_balance), *old_balance = G_SetSLKRows("UnitBalance", balance);
    slkTestData_t *units = parse_slk_string(unit_ui), *old_units = G_SetSLKRows("UnitUI", units);
    slkTestData_t *art = parse_slk_string(unit_art), *old_art = G_SetProfileRows(art);
    stbIniCache_t old_theme = game.config.theme, theme = {0};
    gameClient_t *old_viewer = ui_current_client;
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    int (*old_image)(cstring_t) = game_test_media.ImageIndex;
    T_ASSERT(Stb_IniCacheLoadBuffer(&theme, "[Default]\nCommandButtonNumberOverlay=ShopBadge.blp\n"));
    game.config.theme = theme;
    game_test_media.ImageIndex = ssb_image;
    gi.Write = ssb_frame;
    gameClient_t *viewer = G_GetPlayerEntityByNumber(0)->client;
    UI_SetCurrentClient(viewer);
    gameCommandButton_t buttons[2];
    edict_t *merchant = alloc_test_unit(FS_SLKKey("ngme"), 0, 0);
    merchant->data.UnitProfile = &items_profile;
    merchant->s.player = PLAYER_NEUTRAL_PASSIVE;
    merchant->spawn_time = G_Time();
    G_SetStockSlots(merchant, true, 11);
    shopItemButtonsParams_t query = { .client = viewer, .shop = merchant, .buttons = buttons, .max_buttons = 2 };
    T_EQ(G_GetShopItemButtons(&query), 2);
    T_STREQ(buttons[0].command, "spro");
    T_EQ(buttons[0].number, 2);
    ssb_check_number(&buttons[0], "2", true);
    ssb_check_number(&buttons[1], "0", true);

    edict_t *tavern = alloc_test_unit(FS_SLKKey("ntav"), 0, 0);
    tavern->data.UnitProfile = &units_profile;
    tavern->s.player = viewer->ps.number;
    G_SetStockSlots(tavern, false, 11);
    query.shop = tavern;
    T_EQ(G_GetShopUnitButtons(&query), 2);
    ssb_check_number(&buttons[0], "1", true);
    ssb_check_number(&buttons[1], "0", true);

    gameCommandButton_t const skill = { .command = STR_CmdSelectSkill, .number = 3 };
    ssb_check_number(&skill, "3", true); /* Hero Skills' points sit in the same box in 1.29.2 (#2941) */

    UI_SetCurrentClient(old_viewer);
    gi.Write = old_write;
    game_test_media.ImageIndex = old_image;
    game.config.theme = old_theme;
    Stb_IniCacheFree(&theme);
    reset_entities();
    G_TestPopAbilityConfig();
    free_slk_rows(G_SetProfileRows(old_art));
    free_slk_rows(old_art);
    free_slk_rows(art);
    free_slk_rows(G_SetSLKRows("UnitUI", old_units));
    free_slk_rows(old_units);
    free_slk_rows(units);
    free_slk_rows(G_SetSLKRows("UnitBalance", old_balance));
    free_slk_rows(old_balance);
    free_slk_rows(balance);
    free_slk_rows(G_SetSLKRows("ItemData", old_items));
    free_slk_rows(old_items);
}
#endif
