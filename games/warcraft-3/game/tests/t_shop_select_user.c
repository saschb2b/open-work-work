#ifdef BZ_TESTS
#include "t_utils.h"
#include "../g_minimap_markers.h"
#include "../units/stock.h"

static char const ssu_abilities[] =
    "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataB1\"\nC;X5;K\"DataC1\"\nC;X6;K\"DataD1\"\n"
    "C;Y2;X1;K\"Aneu\"\nC;X2;K\"Aneu\"\nC;X3;K450\nC;X4;K1\nC;X5;K1\nC;X6;K1\n"
    "C;Y3;X1;K\"Ane2\"\nC;X2;K\"Aneu\"\nC;X3;K450\nC;X4;K16\nC;X5;K0\nC;X6;K0\n"
    "C;Y4;X1;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K6\nE\n";

static char const ssu_items[] =
    "C;Y1;X1;K\"itemID\"\nC;X2;K\"file\"\nC;X3;K\"goldcost\"\nC;X4;K\"stockMax\"\n"
    "C;Y2;X1;K\"spro\"\nC;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;X3;K150\nC;X4;K5\nE\n";

static char const ssu_profile[] =
    "[Aneu]\nArt=BTNSelectHeroOn.blp\nUnart=BTNSelectHeroOff.blp\nUnbuttonpos=3,2\n"
    "TargetArt=TestUI\\Models\\anim_projectile.mdx\n"
    "[Ane2]\nArt=BTNSelectHeroOn.blp\nUnart=BTNSelectHeroOff.blp\nUnbuttonpos=3,2\n"
    "[Anei]\nArt=BTNSelectUnit.blp\nButtonpos=3,2\nTip=Select User\nHotkey=U\n"
    "[spro]\nArt=BTNPotion.blp\n"
    "[Errors]\nNotinrange=Target is outside range.\n";

static bool ssu_error_layer;
static char ssu_error[80];

static void ssu_write(pfWriteType_t type, void const *data) {
    if (type == PF_BYTE) ssu_error_layer = *(int32_t const *)data == WC3_LAYER_COMMAND_ERROR;
    if (type != PF_UIFRAME || !ssu_error_layer) return;
    uiFrame_t const *frame = data;
    if (frame->text && *frame->text) strlcpy(ssu_error, frame->text, sizeof(ssu_error));
    ssu_error_layer = false;
}

static void ssu_unicast(edict_t *recipient) { (void)recipient; }

static gameCommandButton_t const *ssu_find_button(gameClient_t *client, edict_t *shop, gameCommandButton_t buttons[12]) {
    uint8_t count = G_GetShopButtons(&(shopItemButtonsParams_t){
        .client = client, .shop = shop, .buttons = buttons, .max_buttons = 12 });
    FOR_LOOP(i, count) if (!strcmp(buttons[i].command, "shopselectuser")) return &buttons[i];
    return NULL;
}

static edict_t *ssu_patron(float x, uint32_t player) {
    static UnitAbilities_t const abilities = { .abilList = "AInv" };
    edict_t *unit = alloc_test_unit(FS_SLKKey("Hpal"), x, 0);
    unit->data.UnitAbilities = &abilities;
    unit->s.player = player;
    G_InitInventory(unit);
    return unit;
}

static edict_t *ssu_visible_arrow(gameClient_t *client) {
    FILTER_EDICTS(effect, effect->inuse && effect->status_effect_code == WC3_EFFECT_SHOP_PATRON_ARROW) {
        if (G_SnapshotCanSeeEntity(client->ps.number, effect)) return effect;
    }
    return NULL;
}

static void ssu_select(edict_t *player, edict_t *target) {
    char argument[16];
    snprintf(argument, sizeof(argument), "%u", (unsigned)target->s.number);
    G_ClientCommand(player, 2, (cstring_t[]){ "select", argument });
}

static void ssu_check_departure(edict_t *player, edict_t *shop, edict_t *preferred, edict_t *nearest) {
    gameClient_t *client = player->client;
    gameCommandButton_t buttons[12];
    preferred->s.origin2.x = 700;
    level.time += 150;
    G_UpdateSelectedShopStock(client);
    T_NULL(G_FindShopPatron(client, shop));
    T_NULL(ssu_visible_arrow(client));
    gameCommandButton_t const *button = ssu_find_button(client, shop, buttons);
    T_ASSERT(button && button->disabled && strstr(button->ubertip, "Nearby Patron"));
    uint32_t const gold_before = client->ps.stats[PLAYERSTATE_RESOURCE_GOLD];
    T_ASSERT(!G_ShopPurchaseItem(player, shop, FS_SLKKey("spro")));
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], gold_before);
    preferred->s.origin2.x = 110;
    level.time += 150;
    G_UpdateSelectedShopStock(client);
    T_EQ(G_FindShopPatron(client, shop), nearest);
    button = ssu_find_button(client, shop, buttons);
    T_ASSERT(button && !button->disabled);
    G_ClientCommand(player, 2, (cstring_t[]){ "button", "shopselectuser" });
    if (client->menu.on_entity_selected) ssu_select(player, preferred);
    ++preferred->spawn_time; /* the same edict now represents a different unit */
    T_EQ(G_FindShopPatron(client, shop), nearest);
    G_ClientCommand(player, 2, (cstring_t[]){ "button", "shopselectuser" });
    if (client->menu.on_entity_selected) ssu_select(player, preferred);
    G_ResetClientViews(); /* shared reset used by both new maps and successful loads */
    T_EQ(G_FindShopPatron(client, shop), nearest);
}

TEST(wc3_shop_select_user, selects_an_eligible_patron_per_machine_and_routes_purchase) {
    static UnitProfile_t const merchandise = { .sellItems = "spro" };
    static UnitAbilities_t const merchant = { .abilList = "Aneu" };
    static UnitAbilities_t const tavern = { .abilList = "Ane2" };
    reset_entities();
    setup_test_world();
    G_ResetClientViews();
    slkTestData_t *ability = parse_slk_string(ssu_abilities), *old_ability = G_SetSLKRows("AbilityData", ability);
    slkTestData_t *items = parse_slk_string(ssu_items), *old_items = G_SetSLKRows("ItemData", items);
    T_ASSERT(G_TestPushAbilityConfig(ssu_profile));
    edict_t *player = G_GetPlayerEntityByNumber(0);
    gameClient_t *client = player->client;
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    bool const saved_connected = client->connected;
    client->connected = true;
    gi.Write = ssu_write;
    gi.unicast = ssu_unicast;
    ssu_error[0] = '\0';
    uint32_t const saved_gold = client->ps.stats[PLAYERSTATE_RESOURCE_GOLD];
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
    edict_t *shop = alloc_test_unit(FS_SLKKey("ngme"), 0, 0);
    shop->s.player = PLAYER_NEUTRAL_PASSIVE;
    shop->data.UnitProfile = &merchandise;
    shop->data.UnitAbilities = &merchant;
    shop->spawn_time = G_Time() - SHOP_OPEN_DELAY - 1;
    gameCommandButton_t buttons[12];
    gameCommandButton_t const *button;
    edict_t *arrow;

    G_SelectEntity(client, shop);
    button = ssu_find_button(client, shop, buttons);
    T_NOT_NULL(button);
    if (button) {
        T_ASSERT(button->disabled);
        T_ASSERT(strstr(button->ubertip, "Nearby Patron"));
        T_EQ(button->x, 3);
        T_EQ(button->y, 2);
    }
    G_ClientCommand(player, 2, (cstring_t[]){ "button", "shopselectuser" });
    T_NULL(client->menu.on_entity_selected);
    shop->data.UnitAbilities = &tavern;
    T_NULL(ssu_find_button(client, shop, buttons));
    shop->data.UnitAbilities = &merchant;

    edict_t *nearest = ssu_patron(32, 0);
    edict_t *preferred = ssu_patron(110, 0);
    edict_t *far = ssu_patron(700, 0);
    T_EQ(G_FindShopPatron(client, shop), nearest);
    button = ssu_find_button(client, shop, buttons);
    T_NOT_NULL(button);
    if (button) T_ASSERT(!button->disabled);
    G_ClientCommand(player, 2, (cstring_t[]){ "button", "shopselectuser" });
    T_NOT_NULL(client->menu.on_entity_selected);
    if (client->menu.on_entity_selected) {
        ssu_select(player, far);
        T_NOT_NULL(client->menu.on_entity_selected);
        T_STREQ(ssu_error, "Target is outside range.");
        T_EQ(G_FindShopPatron(client, shop), nearest);
        ssu_select(player, preferred);
    }
    T_NULL(client->menu.on_entity_selected);
    T_EQ(G_GetMainSelectedUnit(client), shop);
    T_EQ(G_FindShopPatron(client, shop), preferred);
    arrow = ssu_visible_arrow(client);
    T_NOT_NULL(arrow);
    if (arrow) T_EQ(arrow->goalentity, preferred);
    G_ClientCommand(player, 2, (cstring_t[]){ "button", "spro" });
    T_NULL(G_InventoryItem(nearest, 0));
    T_NOT_NULL(G_InventoryItem(preferred, 0));
    T_EQ(client->ps.stats[PLAYERSTATE_RESOURCE_GOLD], 850);

    G_ClientView(player, 1, CLIENT_VIEW_ENTER);
    G_SelectEntity(client, shop);
    Get_Commands_f(player);
    T_EQ(G_FindShopPatron(client, shop), nearest);
    G_ClientCommand(player, 2, (cstring_t[]){ "button", "shopselectuser" });
    T_NOT_NULL(client->menu.on_entity_selected);
    if (client->menu.on_entity_selected) ssu_select(player, nearest);
    edict_t *guest_arrow = ssu_visible_arrow(client);
    T_NOT_NULL(guest_arrow);
    if (guest_arrow) T_EQ(guest_arrow->goalentity, nearest);
    if (arrow) T_ASSERT(!G_SnapshotCanSeeEntity(client->ps.number, arrow));
    G_ClientCommand(player, 2, (cstring_t[]){ "button", "spro" });
    T_NOT_NULL(G_InventoryItem(nearest, 0));
    G_ClientView(player, 1, CLIENT_VIEW_EXIT);
    T_EQ(G_FindShopPatron(client, shop), preferred);
    if (guest_arrow) T_ASSERT(!G_SnapshotCanSeeEntity(client->ps.number, guest_arrow));

    ssu_check_departure(player, shop, preferred, nearest);

    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = saved_gold;
    client->connected = saved_connected;
    gi.Write = old_write;
    gi.unicast = old_unicast;
    G_CommandErrorReset();
    G_ResetClientViews();
    reset_entities();
    G_TestPopAbilityConfig();
    free_slk_rows(G_SetSLKRows("ItemData", old_items));
    free_slk_rows(G_SetSLKRows("AbilityData", old_ability));
    free_slk_rows(old_items);
    free_slk_rows(old_ability);
    free_slk_rows(items);
    free_slk_rows(ability);
}
#endif
