#ifdef BZ_TESTS
/* A shop shows its merchandise to whoever selects it (#1875). 1.29.2 (tools/parity/probes/shop-card-owner.j on
 * (4)LostTemple.w3m): Goblin Merchants owned by Player(1), an enemy, by Player(15), an empty slot since 1.29's 24
 * players, and by Neutral Passive all show their stock with counts on player 0's card, though only Neutral Passive is
 * passive-allied with player 0 (GetPlayerAlliance both ways). The engine showed the card to the shop's passive allies
 * only, so the merchant of input-hud.j's Player(15) had an empty card. Buying stays limited to those allies. */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../units/stock.h"

void setup_test_world(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);

TEST(wc3_shop_card_owner, a_shop_shows_its_stock_to_a_player_it_does_not_serve) {
    static UnitProfile_t profile = { .sellItems = "spro" };
    static UnitAbilities_t abilities = { .abilList = "Aneu", .heroAbilList = "" };
    gameCommandButton_t buttons[12];
    edict_t *shop;
    gameClient_t *client;

    setup_test_world();
    client = g_edicts[0].client;
    client->ps.number = 0;
    client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
    shop = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    shop->data.UnitProfile = &profile;
    shop->data.UnitAbilities = &abilities;
    shop->s.player = 15; /* Player(15): no alliance with player 0 */
    shop->spawn_time = G_Time();
    G_AddStock(shop);
    G_GetStock(shop)->item_slots = 11;
    gi.LinkEntity(shop);
    T_ASSERT(!G_CanUseItemShop(client, shop));
    T_ASSERT(G_ShopShowsMerchandise(client, shop));
    T_EQ(G_GetShopButtons(&(shopItemButtonsParams_t){ .client = client, .shop = shop, .buttons = buttons,
                                                         .max_buttons = 12 }), 1);
    T_STREQ(buttons[0].command, "spro");
    T_ASSERT(!G_ShopPurchaseItem(&g_edicts[0], shop, MAKEFOURCC('s','p','r','o')));
    shop->s.player = PLAYER_NEUTRAL_PASSIVE;
    T_ASSERT(G_CanUseItemShop(client, shop));
    T_ASSERT(G_ShopShowsMerchandise(client, shop));
}

#endif
