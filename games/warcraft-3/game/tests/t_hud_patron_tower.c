#ifdef BZ_TESTS
#include "t_utils.h"
#include "../units/stock.h"
#include "../units/inventory_size.h"

TEST(wc3_hud_matched, idle_arcane_tower) {
    static UnitBalance_t const stationary = { .isBuilding = 1 };
    static UnitWeapons_t const armed = { .attacksEnabled = 1, .attack1 = { .damageDice = 1 } };
    static UnitAbilities_t const skills = { .abilList = "AHta,Adts,Afbt" };
    setup_test_world();
    T_ASSERT(G_TestPushAbilityConfig(
        "[Afbt]\nArt=PASBTNFeedBack.blp\nButtonpos=3,2\n[CmdStop]\nButtonpos=1,0\n"));
    edict_t *unit = alloc_test_unit(FS_SLKKey("hatw"), 0, 0);
    unit->s.flags |= EF_BUILDING;
    unit->data.UnitBalance = &stationary;
    unit->data.UnitWeapons = &armed;
    unit->unit_state->attack1.type = ATK_PIERCE;
    unit->data.UnitAbilities = &skills;
    unit_stand(unit);
    gameCommandButton_t buttons[12];
    uint8_t count = G_GetCommandButtons(unit, buttons, 12);
    bool stop = false, feedback = false;
    FOR_LOOP(i, count) {
        gameCommandButton_t *b = buttons + i;
        if (!strcmp(b->command, STR_CmdStop)) {
            stop = true;
            T_ASSERT(!b->engaged);
        }
        if (!strcmp(b->command, "Afbt")) {
            feedback = true;
            T_ASSERT(b->indicator && b->disabled && !b->indicator_dimmed);
            T_EQ(b->x, 3);
            T_EQ(b->y, 2);
        }
    }
    T_ASSERT(stop);
    T_ASSERT(feedback);
    G_TestPopAbilityConfig();
    reset_entities();
}

static bool hpt_layer;
static int hpt_frames, hpt_titles;

static void hpt_write(pfWriteType_t type, void const *data) {
    if (type == PF_BYTE) hpt_layer = *(int32_t const *)data == LAYER_INVENTORY;
    if (type != PF_UIFRAME || !hpt_layer) return;
    uiFrame_t const *frame = data;
    ++hpt_frames;
    if (frame->flags.type == FT_STRING) ++hpt_titles;
}

static void hpt_unicast(edict_t *player) { (void)player; }

static void hpt_poll(gameClient_t *client) {
    hpt_frames = hpt_titles = 0;
    level.time += 150;
    G_UpdateSelectedShopStock(client);
}

TEST(wc3_hud_matched, merchant_keeps_selection_as_buyers_change) {
    static UnitProfile_t const merchandise = { .sellItems = "spro" };
    static UnitAbilities_t const merchant = { .abilList = "Aneu" }, bags = { .abilList = "AInv" };
    setup_test_world();
    G_ResetClientViews();
    slkTestData_t *rows = parse_slk_string(
        "C;Y1;X1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"DataA1\"\nC;X4;K\"DataB1\"\nC;X5;K\"DataC1\"\nC;X6;K\"DataD1\"\n"
        "C;Y2;X1;K\"Aneu\"\nC;X2;K\"Aneu\"\nC;X3;K450\nC;X4;K1\nC;X5;K1\nC;X6;K1\n"
        "C;Y3;X1;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K6\nE\n");
    slkTestData_t *old = G_SetSLKRows("AbilityData", rows);
    edict_t *player = G_GetPlayerEntityByNumber(0);
    gameClient_t *client = player->client;
    bool connected = client->connected;
    client->connected = true;
    __typeof__(gi.Write) write = gi.Write;
    __typeof__(gi.unicast) unicast = gi.unicast;
    gi.Write = hpt_write;
    gi.unicast = hpt_unicast;
    edict_t *shop = alloc_test_unit(FS_SLKKey("ngme"), 0, 0);
    shop->s.player = PLAYER_NEUTRAL_PASSIVE;
    shop->data.UnitProfile = &merchandise;
    shop->data.UnitAbilities = &merchant;
    shop->spawn_time = G_Time() - SHOP_OPEN_DELAY - 1;
    G_SelectEntity(client, shop);
    hpt_poll(client);
    edict_t *a = alloc_test_unit(FS_SLKKey("Hpal"), 100, 0);
    edict_t *b = alloc_test_unit(FS_SLKKey("Hpal"), 200, 0);
    a->data.UnitAbilities = b->data.UnitAbilities = &bags;
    a->s.player = b->s.player = client->ps.number;
    G_InitInventory(a);
    G_InitInventory(b);
    hpt_poll(client);
    T_EQ(G_FindShopPatron(client, shop), a);
    T_EQ(hpt_titles, 1);
    hpt_poll(client);
    T_EQ(hpt_frames, 0);
    a->s.origin2.x = 700;
    hpt_poll(client);
    T_EQ(G_FindShopPatron(client, shop), b);
    T_EQ(hpt_titles, 1);
    G_RefreshInventoryUI(b);
    hpt_poll(client);
    T_EQ(hpt_titles, 1);
    b->s.origin2.x = 700;
    hpt_poll(client);
    T_ASSERT(hpt_frames > 0 && !hpt_titles);
    T_EQ(G_GetMainSelectedUnit(client), shop);
    gi.Write = write;
    gi.unicast = unicast;
    client->connected = connected;
    G_ResetClientViews();
    reset_entities();
    free_slk_rows(G_SetSLKRows("AbilityData", old));
    free_slk_rows(old);
}
#endif
