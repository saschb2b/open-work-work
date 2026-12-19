#ifdef BZ_TESTS
#include "t_utils.h"
#include "../units/stock.h"

/* The number pad sends `inventory N` itself (#2961), so the command has to hold where the panel offers no click. */
static void itk_press(edict_t *player) { G_ClientCommand(player, 2, (cstring_t[]){ "inventory", "0" }); }

/* 1.29.2 shows the Hero's items beside a selected shop and dims them. The pad's 7 used nothing then, and the first slot
 * again once the Hero was selected (input-number-pad.j). Ours would have used the customer's item. */
TEST(wc3_item_keys, a_selected_shop_keeps_its_customers_items) {
    static UnitProfile_t const merchandise = { .sellItems = "spro" };
    static UnitAbilities_t const merchant = { .abilList = "Apit", .heroAbilList = "" };
    setup_test_world();
    edict_t *player = &g_edicts[0];
    gameClient_t *client = player->client;

    edict_t *shop = alloc_test_unit(FS_SLKKey("hfoo"), 0, 0);
    shop->s.player = client->ps.number;
    shop->data.UnitProfile = &merchandise, shop->data.UnitAbilities = &merchant;
    shop->collision = 32.0f, shop->spawn_time = G_Time() - SHOP_OPEN_DELAY - 1;
    edict_t *hero = alloc_test_unit(FS_SLKKey("Hpal"), 100, 0);
    hero->s.player = client->ps.number;
    hero->svflags |= SVF_MONSTER, hero->targtype = TARG_GROUND;
    hero->health.value = hero->health.max_value = 100;
    edict_t *scroll = alloc_test_unit(FS_SLKKey("spro"), 100, 0);
    SP_SpawnItem(scroll), gi.LinkEntity(scroll);
    T_ASSERT(G_AddItemToSlot(hero, scroll, 0));
    uint32_t const charges = G_ItemCharges(scroll);
    T_ASSERT(charges > 0);

    G_SelectEntity(client, shop);
    T_EQ(G_FindShopPatron(client, shop), hero);
    itk_press(player);
    T_EQ(G_InventoryItem(hero, 0), scroll);
    T_EQ(G_ItemCharges(scroll), charges);

    G_DeselectEntity(client, shop);
    G_SelectEntity(client, hero);
    itk_press(player);
    T_ASSERT(G_InventoryItem(hero, 0) != scroll || G_ItemCharges(scroll) < charges);
}
#endif
