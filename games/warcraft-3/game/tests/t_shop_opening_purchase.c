#ifdef BZ_TESTS
#include "t_utils.h"
#include "../units/stock.h"

static char const sop_abilities[] =
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataB1\"\nC;X5;K\"DataC1\"\nC;X6;K\"DataD1\"\n"
    "C;Y2;X1;K\"Aneu\"\nC;X2;K\"Aneu\"\nC;X3;K450\nC;X4;K2\nC;X5;K1\nC;X6;K1\n"
    "C;Y3;X1;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K6\nE\n";

static bool sop_error_layer;
static unsigned sop_visible_errors;

static void sop_write(pfWriteType_t type, void const *data) {
    if (type == PF_BYTE) sop_error_layer = *(int32_t const *)data == WC3_LAYER_COMMAND_ERROR;
    if (type != PF_UIFRAME || !sop_error_layer) return;
    uiFrame_t const *frame = data;
    if (frame->text && *frame->text) ++sop_visible_errors;
    sop_error_layer = false;
}

static void sop_unicast(edict_t *recipient) { (void)recipient; }

static edict_t *sop_shop(uint32_t id, UnitProfile_t const *profile) {
    static UnitAbilities_t const abilities = { .abilList = "Aneu" };
    edict_t *shop = alloc_test_unit(id, 0, 0);
    shop->s.player = PLAYER_NEUTRAL_PASSIVE;
    shop->data.UnitProfile = profile;
    shop->data.UnitAbilities = &abilities;
    shop->spawn_time = G_Time();
    return shop;
}

static edict_t *sop_patron(float x, uint32_t player) {
    static UnitAbilities_t const abilities = { .abilList = "AInv" };
    edict_t *patron = alloc_test_unit(FS_SLKKey("Hpal"), x, 0);
    patron->s.player = player;
    patron->data.UnitAbilities = &abilities;
    patron->svflags |= SVF_MONSTER;
    G_InitInventory(patron);
    return patron;
}

TEST(wc3_shop_opening_purchase, stocked_merchant_waits_for_patron_activation_without_a_cooldown_or_error) {
    static UnitProfile_t const profile = { .sellItems = "cnob" };
    static char const items[] =
        "C;Y1;X1;K\"itemID\"\nC;X2;K\"file\"\nC;X3;K\"goldcost\"\nC;X4;K\"stockMax\"\nC;X5;K\"stockRegen\"\n"
        "C;Y2;X1;K\"cnob\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K175\nC;X4;K1\nC;X5;K90\nE\n";
    reset_entities();
    setup_test_world();
    G_ResetClientViews();
    T_ASSERT(G_TestPushAbilityConfig("[cnob]\nArt=BTNCirclet.blp\n"));
    slkTestData_t *ability = parse_slk_string(sop_abilities), *old_ability = G_SetSLKRows("AbilityData", ability);
    slkTestData_t *item_rows = parse_slk_string(items), *old_items = G_SetSLKRows("ItemData", item_rows);
    edict_t *player = G_GetPlayerEntityByNumber(0);
    gameClient_t *client = player->client;
    edict_t *patron = sop_patron(250, client->ps.number);
    edict_t *shop = sop_shop(FS_SLKKey("ngme"), &profile);
    gameCommandButton_t button;
    shopItemButtonsParams_t query = { .client = client, .shop = shop, .buttons = &button, .max_buttons = 1 };
    bool const connected = client->connected;
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    client->connected = true;
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 5000;
    gi.Write = sop_write;
    gi.unicast = sop_unicast;
    sop_visible_errors = 0;
    sop_error_layer = false;
    G_SetStockSlots(shop, true, 11);
    G_SelectEntity(client, shop);

    level.time = shop->spawn_time + SHOP_OPEN_DELAY;
    T_EQ(G_GetShopItemButtons(&query), 1);
    T_ASSERT(button.disabled && button.unmet && strstr(button.ubertip, "Nearby Patron"));
    T_ASSERT(button.stock_count);
    T_EQ(button.number, 1);
    T_EQ(button.cooldown_start_time, 0);
    T_EQ(button.cooldown_end_time, 0);
    T_NULL(G_FindShopPatron(client, shop));
    G_ClientCommand(player, 2, (cstring_t[]){ "button", "cnob" });
    T_ASSERT(!G_ShopPurchaseItem(player, shop, FS_SLKKey("cnob")));
    T_EQ(sop_visible_errors, 0);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 5000);
    T_EQ(G_GetStock(shop)->items[0].current, 1);
    T_NULL(G_InventoryItem(patron, 0));

    client->shop_patron_refresh_ms = level.time;
    G_UpdateSelectedShopStock(client);
    client->commands_dirty = false;
    ++level.time;
    G_UpdateSelectedShopStock(client);
    T_ASSERT(client->commands_dirty);
    T_EQ(G_GetShopItemButtons(&query), 1);
    T_ASSERT(!button.disabled);
    T_EQ(G_FindShopPatron(client, shop), patron);
    G_ClientCommand(player, 2, (cstring_t[]){ "button", "cnob" });
    T_NOT_NULL(G_InventoryItem(patron, 0));
    T_EQ(sop_visible_errors, 0);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 4825);
    T_EQ(G_GetStock(shop)->items[0].current, 0);

    client->connected = connected;
    gi.Write = old_write;
    gi.unicast = old_unicast;
    G_ResetClientViews();
    reset_entities();
    G_TestPopAbilityConfig();
    free_slk_rows(G_SetSLKRows("AbilityData", old_ability));
    free_slk_rows(old_ability);
    free_slk_rows(G_SetSLKRows("ItemData", old_items));
    free_slk_rows(old_items);
}

TEST(wc3_shop_opening_purchase, zero_start_mercenary_waits_until_after_the_opening_boundary) {
    static UnitProfile_t const profile = { .sellUnits = "nftb" };
    static char const unit_balance[] =
        "C;Y1;X1;K\"unitBalanceID\"\nC;X2;K\"stockMax\"\nC;X3;K\"stockStart\"\nC;X4;K\"goldcost\"\n"
        "C;X5;K\"lumbercost\"\nC;X6;K\"fused\"\nC;X7;K\"HP\"\n"
        "C;Y2;X1;K\"nftb\"\nC;X2;K1\nC;X3;K0\nC;X4;K245\nC;X5;K30\nC;X6;K3\nC;X7;K100\nE\n";
    static char const unit_ui[] =
        "C;Y1;X1;K\"unitUIID\"\nC;X2;K\"file\"\n"
        "C;Y2;X1;K\"nftb\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nE\n";
    reset_entities();
    setup_test_world();
    slkTestData_t *ability = parse_slk_string(sop_abilities), *old_ability = G_SetSLKRows("AbilityData", ability);
    slkTestData_t *balance = parse_slk_string(unit_balance), *old_balance = G_SetSLKRows("UnitBalance", balance);
    slkTestData_t *units = parse_slk_string(unit_ui), *old_units = G_SetSLKRows("UnitUI", units);
    edict_t *player = G_GetPlayerEntityByNumber(0);
    gameClient_t *client = player->client;
    edict_t *patron = sop_patron(200, client->ps.number);
    edict_t *shop = sop_shop(FS_SLKKey("nmer"), &profile);
    uint32_t const hired_id = FS_SLKKey("nftb");
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 5000;
    client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 5000;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 24;
    client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 2;
    G_SetStockSlots(shop, false, 11);
    T_EQ(G_FindUnitShopPatron(client, shop), patron);
    T_ASSERT(G_ShopSellsUnit(shop, hired_id));
    T_EQ(G_GetStock(shop)->units[0].current, 1);

    level.time = shop->spawn_time + SHOP_OPEN_DELAY;
    T_ASSERT(!G_ShopPurchaseUnit(player, shop, hired_id));
    T_EQ(G_GetStock(shop)->units[0].current, 1);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 5000);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 5000);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED], 2);

    ++level.time;
    T_ASSERT(G_ShopPurchaseUnit(player, shop, hired_id));
    T_EQ(G_GetStock(shop)->units[0].current, 0);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 4755);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER], 4970);
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED], 5);

    reset_entities();
    free_slk_rows(G_SetSLKRows("AbilityData", old_ability));
    free_slk_rows(old_ability);
    free_slk_rows(G_SetSLKRows("UnitBalance", old_balance));
    free_slk_rows(old_balance);
    free_slk_rows(G_SetSLKRows("UnitUI", old_units));
    free_slk_rows(old_units);
}
#endif
