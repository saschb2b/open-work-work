#ifdef BZ_TESTS
#include "t_utils.h"
#include "../units/stock.h"

static char const msc_abilities[] =
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataB1\"\nC;X5;K\"DataC1\"\nC;X6;K\"DataD1\"\n"
    "C;Y2;X1;K\"Ane2\"\nC;X2;K\"Ane2\"\nC;X3;K450\nC;X4;K16\nC;X5;K0\nC;X6;K0\n"
    "C;Y3;X1;K\"Aall\"\nC;X2;K\"Aall\"\nC;X3;K450\nC;X4;K1\nC;X5;K1\nC;X6;K1\n"
    "C;Y4;X1;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K6\nE\n";

static char const msc_unit_balance[] =
    "C;Y1;X1;K\"unitBalanceID\"\nC;X2;K\"goldcost\"\nC;X3;K\"lumbercost\"\nC;X4;K\"fused\"\n"
    "C;X5;K\"stockMax\"\nC;X6;K\"stockRegen\"\nC;X7;K\"stockStart\"\nC;X8;K\"bldtm\"\nC;X9;K\"HP\"\n"
    "C;Y2;X1;K\"h000\"\nC;X2;K100\nC;X3;K0\nC;X4;K0\nC;X5;K2\nC;X6;K60\nC;X7;K0\nC;X8;K5\nC;X9;K100\n"
    "C;Y3;X1;K\"h001\"\nC;X2;K100\nC;X3;K0\nC;X4;K0\nC;X5;K2\nC;X6;K30\nC;X7;K0\nC;X8;K5\nC;X9;K100\n"
    "C;Y4;X1;K\"hfoo\"\nC;X2;K135\nC;X3;K0\nC;X4;K2\nC;X5;K3\nC;X6;K30\nC;X7;K0\nC;X8;K20\nC;X9;K420\n"
    "C;Y5;X1;K\"n001\"\nC;X2;K0\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K1\nC;X9;K1000\n"
    "C;Y6;X1;K\"n002\"\nC;X2;K0\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K1\nC;X9;K1000\n"
    "C;Y7;X1;K\"hbar\"\nC;X2;K0\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K1\nC;X9;K1500\n"
    "C;Y8;X1;K\"hba2\"\nC;X2;K0\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K1\nC;X9;K1500\n"
    "C;Y9;X1;K\"hvlt\"\nC;X2;K0\nC;X3;K0\nC;X4;K0\nC;X5;K0\nC;X6;K0\nC;X7;K0\nC;X8;K1\nC;X9;K500\nE\n";

static char const msc_unit_ui[] =
    "C;Y1;X1;K\"unitUIID\"\nC;X2;K\"file\"\n"
    "C;Y2;X1;K\"h000\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y3;X1;K\"h001\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y4;X1;K\"hfoo\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nE\n";

static char const msc_item_data[] =
    "C;Y1;X1;K\"itemID\"\nC;X2;K\"file\"\nC;X3;K\"goldcost\"\nC;X4;K\"stockMax\"\nC;X5;K\"stockRegen\"\n"
    "C;Y2;X1;K\"sreg\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K100\nC;X4;K2\nC;X5;K90\nE\n";

static char const msc_upgrade_data[] =
    "C;Y1;X1;K\"upgradeid\"\nC;X2;K\"goldbase\"\nC;X3;K\"lumberbase\"\nC;X4;K\"timebase\"\nC;X5;K\"maxlevel\"\n"
    "C;Y2;X1;K\"Rhde\"\nC;X2;K150\nC;X3;K100\nC;X4;K45\nC;X5;K1\nE\n";

static bool msc_error_layer;
static unsigned msc_visible_errors;
static char msc_last_error[128];

static void msc_write(pfWriteType_t type, void const *data) {
    if (type == PF_BYTE) msc_error_layer = *(int32_t const *)data == WC3_LAYER_COMMAND_ERROR;
    if (type != PF_UIFRAME || !msc_error_layer) return;
    uiFrame_t const *frame = data;
    if (frame->text && *frame->text) {
        ++msc_visible_errors;
        strlcpy(msc_last_error, frame->text, sizeof(msc_last_error));
    }
    msc_error_layer = false;
}

static void msc_unicast(edict_t *recipient) { (void)recipient; }

typedef struct {
    slkTestData_t *abil, *old_abil;
    slkTestData_t *bal, *old_bal;
    slkTestData_t *ui, *old_ui;
    slkTestData_t *items, *old_items;
    slkTestData_t *upgs, *old_upgs;
    void (*old_write)(pfWriteType_t, void const *);
    void (*old_unicast)(edict_t *);
    bool old_connected;
    edict_t *player;
    gameClient_t *client;
} mscFixture_t;

static void msc_begin(mscFixture_t *f) {
    memset(f, 0, sizeof(*f));
    reset_entities();
    setup_test_world();
    G_ResetClientViews();
    G_CommandErrorReset();
    f->abil = parse_slk_string(msc_abilities);
    f->old_abil = G_SetSLKRows("AbilityData", f->abil);
    f->bal = parse_slk_string(msc_unit_balance);
    f->old_bal = G_SetSLKRows("UnitBalance", f->bal);
    f->ui = parse_slk_string(msc_unit_ui);
    f->old_ui = G_SetSLKRows("UnitUI", f->ui);
    f->items = parse_slk_string(msc_item_data);
    f->old_items = G_SetSLKRows("ItemData", f->items);
    f->upgs = parse_slk_string(msc_upgrade_data);
    f->old_upgs = G_SetSLKRows("UpgradeData", f->upgs);
    T_ASSERT(G_TestPushAbilityConfig(
        "[h000]\nArt=BTNFootman.blp\nButtonpos=0,0\n"
        "[h001]\nArt=BTNFootman.blp\nButtonpos=1,0\n"
        "[hfoo]\nArt=BTNFootman.blp\nButtonpos=0,0\n"
        "[sreg]\nArt=BTNScroll.blp\nButtonpos=0,0\n"
        "[Rhde]\nArt=BTNDefend.blp\nButtonpos=0,2\n"));
    f->player = G_GetPlayerEntityByNumber(0);
    f->client = f->player->client;
    f->old_connected = f->client->connected;
    f->old_write = gi.Write;
    f->old_unicast = gi.unicast;
    f->client->connected = true;
    f->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
    f->client->ps.stats[PLAYERSTATE_RESOURCE_LUMBER] = 1000;
    f->client->ps.stats[PLAYERSTATE_RESOURCE_FOOD_CAP] = 50;
    gi.Write = msc_write;
    gi.unicast = msc_unicast;
    msc_visible_errors = 0;
    msc_error_layer = false;
    msc_last_error[0] = '\0';
}

static void msc_end(mscFixture_t *f) {
    gi.Write = f->old_write;
    gi.unicast = f->old_unicast;
    f->client->connected = f->old_connected;
    G_ResetClientViews();
    reset_entities();
    G_TestPopAbilityConfig();
    free_slk_rows(G_SetSLKRows("UpgradeData", f->old_upgs));
    free_slk_rows(f->old_upgs);
    free_slk_rows(G_SetSLKRows("ItemData", f->old_items));
    free_slk_rows(f->old_items);
    free_slk_rows(G_SetSLKRows("UnitUI", f->old_ui));
    free_slk_rows(f->old_ui);
    free_slk_rows(G_SetSLKRows("UnitBalance", f->old_bal));
    free_slk_rows(f->old_bal);
    free_slk_rows(G_SetSLKRows("AbilityData", f->old_abil));
    free_slk_rows(f->old_abil);
}

static edict_t *msc_unit(uint32_t id, float x, float y, UnitProfile_t const *profile,
                         UnitAbilities_t const *abilities) {
    static UnitAbilities_t const empty_abils = { 0 };
    static UnitProfile_t const empty_profile = { 0 };
    edict_t *u = alloc_test_unit(id, x, y);
    u->s.player = 0;
    u->svflags |= SVF_MONSTER;
    u->data.UnitProfile = profile ? profile : &empty_profile;
    u->data.UnitAbilities = abilities ? abilities : &empty_abils;
    u->spawn_time = G_Time();
    return u;
}

static uint32_t msc_count_units(uint32_t class_id) {
    uint32_t count = 0;
    FILTER_EDICTS(ent, ent->inuse && ent->class_id == class_id && !M_IsDead(ent) &&
                  !G_UnitHasFlag(ent, UNIT_FLAG_TRAINING)) {
        count++;
    }
    return count;
}

static uint32_t msc_count_inventory(edict_t *carrier) {
    uint32_t count = 0;
    FOR_LOOP(i, MAX_INVENTORY) if (G_InventoryItem(carrier, i)) count++;
    return count;
}

TEST(wc3_multi_shop, unit_shops_without_aneu_spawn_one_creep_from_each_selected_shrine) {
    static UnitProfile_t const shrine_profile = { .sellUnits = "h000" };
    mscFixture_t f;
    edict_t *shrines[3];

    msc_begin(&f);
    FOR_LOOP(i, 3) {
        shrines[i] = msc_unit(FS_SLKKey("n001"), (float)i * 256.0f, 0.0f, &shrine_profile, NULL);
        G_SetStockSlots(shrines[i], false, 11);
        G_SelectEntity(f.client, shrines[i]);
    }
    level.time = shrines[0]->spawn_time + SHOP_OPEN_DELAY + 100u;

    G_ClientCommand(f.player, 2, (cstring_t[]){ "button", "h000" });

    T_EQ(msc_count_units(FS_SLKKey("h000")), 3u);
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 700u);
    FOR_LOOP(i, 3) T_EQ(G_GetStock(shrines[i])->units[0].current, 1);
    T_EQ(msc_visible_errors, 0u);
    msc_end(&f);
}

TEST(wc3_multi_shop, unit_shops_partial_stock_and_partial_patron_stay_enabled_and_sell_from_eligible_peers) {
    static UnitProfile_t const shrine_profile = { .sellUnits = "h000" };
    static UnitAbilities_t const ane2_abils = { .abilList = "Ane2" };
    mscFixture_t f;
    edict_t *shrines[3], *patron;
    gameCommandButton_t buttons[4];
    shopItemButtonsParams_t query;

    msc_begin(&f);
    /* Shrine 0 is isolated out of patron range; shrines 1 and 2 have the patron nearby. */
    shrines[0] = msc_unit(FS_SLKKey("n001"), -1400.0f, 0.0f, &shrine_profile, &ane2_abils);
    shrines[1] = msc_unit(FS_SLKKey("n001"), -128.0f, 0.0f, &shrine_profile, &ane2_abils);
    shrines[2] = msc_unit(FS_SLKKey("n001"), 128.0f, 0.0f, &shrine_profile, &ane2_abils);
    patron = msc_unit(FS_SLKKey("hfoo"), 0.0f, 0.0f, NULL, NULL);
    (void)patron;
    FOR_LOOP(i, 3) {
        G_SetStockSlots(shrines[i], false, 11);
        G_SelectEntity(f.client, shrines[i]);
    }
    level.time = shrines[0]->spawn_time + SHOP_OPEN_DELAY + 100u;
    T_EQ(G_GetMainSelectedUnit(f.client), shrines[0]);
    T_NULL(G_FindUnitShopPatron(f.client, shrines[0]));
    T_NOT_NULL(G_FindUnitShopPatron(f.client, shrines[1]));

    query = (shopItemButtonsParams_t){ .client = f.client, .shop = shrines[0], .buttons = buttons, .max_buttons = 4 };
    T_EQ(G_GetShopButtons(&query), 1u);
    T_ASSERT(!buttons[0].disabled);
    T_EQ(buttons[0].number, 2u);

    G_ClientCommand(f.player, 2, (cstring_t[]){ "button", "h000" });
    T_EQ(msc_count_units(FS_SLKKey("h000")), 2u);
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 800u);
    T_EQ(G_GetStock(shrines[0])->units[0].current, 2);
    T_EQ(G_GetStock(shrines[1])->units[0].current, 1);
    T_EQ(G_GetStock(shrines[2])->units[0].current, 1);
    T_EQ(msc_visible_errors, 0u);
    msc_end(&f);
}

TEST(wc3_multi_shop, unit_shops_stock_badge_shows_max_and_partial_gold_suppresses_error) {
    static UnitProfile_t const shrine_profile = { .sellUnits = "h000" };
    mscFixture_t f;
    edict_t *shrines[3];
    gameCommandButton_t buttons[4];
    shopItemButtonsParams_t query;

    msc_begin(&f);
    FOR_LOOP(i, 3) {
        shrines[i] = msc_unit(FS_SLKKey("n001"), (float)i * 256.0f, 0.0f, &shrine_profile, NULL);
        G_SetStockSlots(shrines[i], false, 11);
    }
    level.time = shrines[0]->spawn_time + SHOP_OPEN_DELAY + 100u;

    /* Set stocks to (0, 1, 2) by purchasing directly from shrine 0 twice and shrine 1 once. */
    T_ASSERT(G_ShopPurchaseUnit(f.player, shrines[0], FS_SLKKey("h000")));
    T_ASSERT(G_ShopPurchaseUnit(f.player, shrines[0], FS_SLKKey("h000")));
    T_ASSERT(G_ShopPurchaseUnit(f.player, shrines[1], FS_SLKKey("h000")));
    T_ASSERT(G_ShopSellsUnit(shrines[2], FS_SLKKey("h000")));
    T_EQ(G_GetStock(shrines[0])->units[0].current, 0);
    T_EQ(G_GetStock(shrines[1])->units[0].current, 1);
    T_EQ(G_GetStock(shrines[2])->units[0].current, 2);

    FOR_LOOP(i, 3) G_SelectEntity(f.client, shrines[i]);
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
    query = (shopItemButtonsParams_t){ .client = f.client, .shop = shrines[0], .buttons = buttons, .max_buttons = 4 };
    T_EQ(G_GetShopButtons(&query), 1u);
    T_ASSERT(!buttons[0].disabled);
    T_EQ(buttons[0].number, 2u); /* retail 1.29.2 shows max(0, 1, 2) = 2 */

    /* Partial gold (150 for 2 stocked shrines, cost 100): shrine 1 sells, shrine 2 fails quietly. */
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 150;
    G_ClientCommand(f.player, 2, (cstring_t[]){ "button", "h000" });
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 50u);
    T_EQ(G_GetStock(shrines[1])->units[0].current, 0);
    T_EQ(G_GetStock(shrines[2])->units[0].current, 2);
    T_EQ(msc_visible_errors, 0u);

    /* Zero succeed (50 gold, shrine 0 has stock 0, shrine 2 has stock 2): reports Nogold once, not Outofstock. */
    G_ClientCommand(f.player, 2, (cstring_t[]){ "button", "h000" });
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 50u);
    T_EQ(G_GetStock(shrines[2])->units[0].current, 2);
    T_EQ(msc_visible_errors, 1u);
    T_ASSERT(strstr(msc_last_error, "gold") != NULL || strstr(msc_last_error, "Gold") != NULL);
    msc_end(&f);
}

TEST(wc3_multi_shop, mixed_shop_types_only_sell_from_focused_subgroup) {
    static UnitProfile_t const shrine_profile = { .sellUnits = "h000" };
    mscFixture_t f;
    edict_t *a[2], *b[2];

    msc_begin(&f);
    FOR_LOOP(i, 2) {
        a[i] = msc_unit(FS_SLKKey("n001"), (float)i * 256.0f, 0.0f, &shrine_profile, NULL);
        b[i] = msc_unit(FS_SLKKey("n002"), (float)i * 256.0f, 320.0f, &shrine_profile, NULL);
        G_SetStockSlots(a[i], false, 11);
        G_SetStockSlots(b[i], false, 11);
        G_SelectEntity(f.client, a[i]);
        G_SelectEntity(f.client, b[i]);
    }
    T_ASSERT(G_FocusSelectedUnit(f.client, a[0]));
    level.time = a[0]->spawn_time + SHOP_OPEN_DELAY + 100u;

    G_ClientCommand(f.player, 2, (cstring_t[]){ "button", "h000" });

    T_EQ(msc_count_units(FS_SLKKey("h000")), 2u);
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 800u);
    T_ASSERT(G_ShopSellsUnit(b[0], FS_SLKKey("h000")));
    T_ASSERT(G_ShopSellsUnit(b[1], FS_SLKKey("h000")));
    T_EQ(G_GetStock(a[0])->units[0].current, 1);
    T_EQ(G_GetStock(a[1])->units[0].current, 1);
    T_EQ(G_GetStock(b[0])->units[0].current, 2);
    T_EQ(G_GetStock(b[1])->units[0].current, 2);
    msc_end(&f);
}

TEST(wc3_multi_shop, item_shops_buy_one_item_from_each_selected_shop) {
    static UnitProfile_t const vault_profile = { .makeItems = "sreg" };
    static UnitAbilities_t const vault_abils = { .abilList = "Aall" };
    static UnitAbilities_t const hero_abils = { .abilList = "AInv" };
    mscFixture_t f;
    edict_t *vaults[3], *hero;

    msc_begin(&f);
    FOR_LOOP(i, 3) {
        vaults[i] = msc_unit(FS_SLKKey("hvlt"), (float)((int)i - 1) * 128.0f, 0.0f, &vault_profile, &vault_abils);
        G_SetStockSlots(vaults[i], true, 11);
        G_SelectEntity(f.client, vaults[i]);
    }
    hero = msc_unit(FS_SLKKey("Hpal"), 0.0f, 64.0f, NULL, &hero_abils);
    G_InitInventory(hero);
    level.time = vaults[0]->spawn_time + SHOP_OPEN_DELAY + 100u;

    G_ClientCommand(f.player, 2, (cstring_t[]){ "button", "sreg" });

    T_EQ(msc_count_inventory(hero), 3u);
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 700u);
    FOR_LOOP(i, 3) T_EQ(G_GetStock(vaults[i])->items[0].current, 1);
    T_EQ(msc_visible_errors, 0u);
    msc_end(&f);
}

TEST(wc3_multi_shop, restock_refresh_dirties_commands_when_non_main_selected_shop_restocks) {
    static UnitProfile_t const shrine_profile = { .sellUnits = "h001" };
    mscFixture_t f;
    edict_t *shrines[2];

    msc_begin(&f);
    FOR_LOOP(i, 2) {
        shrines[i] = msc_unit(FS_SLKKey("n001"), (float)i * 256.0f, 0.0f, &shrine_profile, NULL);
        G_SetStockSlots(shrines[i], false, 11);
    }
    level.time = shrines[0]->spawn_time + SHOP_OPEN_DELAY + 100u;
    /* Deplete shrine 1 earlier than shrine 0 so shrine 1 restocks first. */
    T_ASSERT(G_ShopPurchaseUnit(f.player, shrines[1], FS_SLKKey("h001")));
    T_ASSERT(G_ShopPurchaseUnit(f.player, shrines[1], FS_SLKKey("h001")));
    level.time += 10000u;
    T_ASSERT(G_ShopPurchaseUnit(f.player, shrines[0], FS_SLKKey("h001")));
    T_ASSERT(G_ShopPurchaseUnit(f.player, shrines[0], FS_SLKKey("h001")));
    T_EQ(G_GetStock(shrines[0])->units[0].current, 0);
    T_EQ(G_GetStock(shrines[1])->units[0].current, 0);

    G_SelectEntity(f.client, shrines[0]);
    G_SelectEntity(f.client, shrines[1]);
    T_EQ(G_GetMainSelectedUnit(f.client), shrines[0]);
    f.client->commands_dirty = false;

    /* Advance past shrine 1's 30 s restock while shrine 0 is still cooling down. */
    level.time += 21000u;
    G_UpdateSelectedShopStock(f.client);
    T_ASSERT(f.client->commands_dirty);
    T_EQ(G_GetStock(shrines[0])->units[0].current, 0);
    T_EQ(G_GetStock(shrines[1])->units[0].current, 1);
    msc_end(&f);
}

TEST(wc3_multi_shop, multi_selected_barracks_train_shortest_queue_first_and_research_picks_shortest) {
    static UnitProfile_t const bar_profile = { .trains = "hfoo", .researches = "Rhde" };
    mscFixture_t f;
    edict_t *bars[3], *other;

    msc_begin(&f);
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 3000;
    FOR_LOOP(i, 3) {
        bars[i] = msc_unit(FS_SLKKey("hbar"), (float)i * 256.0f, 0.0f, &bar_profile, NULL);
    }
    other = msc_unit(FS_SLKKey("hba2"), 0.0f, 320.0f, &bar_profile, NULL);

    /* Unequal queues: bar 0 has 2, bar 1 has 1, bar 2 has 0. */
    T_ASSERT(SP_TrainUnit(bars[0], FS_SLKKey("hfoo")));
    T_ASSERT(SP_TrainUnit(bars[0], FS_SLKKey("hfoo")));
    T_ASSERT(SP_TrainUnit(bars[1], FS_SLKKey("hfoo")));
    T_EQ(G_ProductionQueueCount(bars[0]), 2u);
    T_EQ(G_ProductionQueueCount(bars[1]), 1u);
    T_EQ(G_ProductionQueueCount(bars[2]), 0u);

    FOR_LOOP(i, 3) G_SelectEntity(f.client, bars[i]);
    G_SelectEntity(f.client, other);
    T_ASSERT(G_FocusSelectedUnit(f.client, bars[0]));

    /* One click queues 1 Footman at every selected Barracks in the focused subgroup, not hba2. */
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 2000;
    G_ClientCommand(f.player, 2, (cstring_t[]){ "button", "hfoo" });
    T_EQ(G_ProductionQueueCount(bars[0]), 3u);
    T_EQ(G_ProductionQueueCount(bars[1]), 2u);
    T_EQ(G_ProductionQueueCount(bars[2]), 1u);
    T_EQ(G_ProductionQueueCount(other), 0u);
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 1595u);
    T_EQ(msc_visible_errors, 0u);

    /* Partial gold (200 for cost 135): shortest queue (bar 2) gets the Footman, no error spam. */
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 200;
    G_ClientCommand(f.player, 2, (cstring_t[]){ "button", "hfoo" });
    T_EQ(G_ProductionQueueCount(bars[0]), 3u);
    T_EQ(G_ProductionQueueCount(bars[1]), 2u);
    T_EQ(G_ProductionQueueCount(bars[2]), 2u);
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 65u);
    T_EQ(msc_visible_errors, 0u);

    /* Research picks the single shortest-queue Barracks (bar 1 and bar 2 tie at 2; bar 1 is earlier). */
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 500;
    G_ClientCommand(f.player, 2, (cstring_t[]){ "research", "Rhde" });
    T_EQ(G_ProductionQueueCount(bars[0]), 3u);
    T_EQ(G_ProductionQueueCount(bars[1]), 3u);
    T_EQ(G_ProductionQueueCount(bars[2]), 2u);
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 350u);

    /* Zero gold reports the refusal once across all three Barracks, not once per building. */
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 50;
    G_ClientCommand(f.player, 2, (cstring_t[]){ "button", "hfoo" });
    T_EQ(msc_visible_errors, 1u);
    msc_end(&f);
}

TEST(wc3_multi_shop, item_shops_partial_stock_and_partial_inventory_space) {
    static UnitProfile_t const vault_profile = { .makeItems = "sreg" };
    static UnitAbilities_t const vault_abils = { .abilList = "Aall" };
    static UnitAbilities_t const hero_abils = { .abilList = "AInv" };
    mscFixture_t f;
    edict_t *vaults[3], *hero;
    gameCommandButton_t buttons[4];
    shopItemButtonsParams_t query;

    msc_begin(&f);
    FOR_LOOP(i, 3) {
        vaults[i] = msc_unit(FS_SLKKey("hvlt"), (float)((int)i - 1) * 128.0f, 0.0f, &vault_profile, &vault_abils);
        G_SetStockSlots(vaults[i], true, 11);
    }
    hero = msc_unit(FS_SLKKey("Hpal"), 0.0f, 64.0f, NULL, &hero_abils);
    G_InitInventory(hero);
    level.time = vaults[0]->spawn_time + SHOP_OPEN_DELAY + 100u;

    /* Deplete vault 0 completely (2 buys into hero), leaving 4 free inventory slots and stocks (0, 2, 2). */
    T_ASSERT(G_ShopPurchaseItem(f.player, vaults[0], FS_SLKKey("sreg")));
    T_ASSERT(G_ShopPurchaseItem(f.player, vaults[0], FS_SLKKey("sreg")));
    T_EQ(G_GetStock(vaults[0])->items[0].current, 0);

    /* Fill 3 more slots so only 1 slot remains free. */
    FOR_LOOP(i, 3) {
        edict_t *filler = SP_SpawnAtLocation(FS_SLKKey("sreg"), 0, &hero->s.origin2);
        T_NOT_NULL(filler);
        T_ASSERT(G_PickupItem(hero, filler));
    }
    T_EQ(msc_count_inventory(hero), 5u);

    FOR_LOOP(i, 3) G_SelectEntity(f.client, vaults[i]);
    query = (shopItemButtonsParams_t){ .client = f.client, .shop = vaults[0], .buttons = buttons, .max_buttons = 4 };
    T_EQ(G_GetShopButtons(&query), 1u);
    T_ASSERT(!buttons[0].disabled);
    T_EQ(buttons[0].number, 2u);

    /* 1 free slot: vault 1 sells quietly, vault 2 fails quietly (0 errors). */
    f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
    G_ClientCommand(f.player, 2, (cstring_t[]){ "button", "sreg" });
    T_EQ(msc_count_inventory(hero), 6u);
    T_EQ(f.client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 900u);
    T_EQ(G_GetStock(vaults[1])->items[0].current, 1);
    T_EQ(G_GetStock(vaults[2])->items[0].current, 2);
    T_EQ(msc_visible_errors, 0u);

    /* 0 free slots: reports Inventoryfull once (preferring stocked vault 1 over out-of-stock vault 0). */
    G_ClientCommand(f.player, 2, (cstring_t[]){ "button", "sreg" });
    T_EQ(msc_visible_errors, 1u);
    msc_end(&f);
}
#endif
