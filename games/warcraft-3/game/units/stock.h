/* units/stock.h - shop merchandise declarations of units/g_stock.c that one domain needs (the rest are in
 * g_local.h until they move). */
#ifndef UNITS_STOCK_H
#define UNITS_STOCK_H

#include "g_local.h"

/* Whether `client`'s command card lists `shop`'s merchandise: any open shop does, whoever owns it (#1875). Buying is
 * G_CanUseItemShop/G_CanUseUnitShop. */
bool G_ShopShowsMerchandise(gameClient_t *client, edict_t const *shop);

/* Resource amounts quoted for a carried item and paid by the pawn order. */
typedef struct {
    uint32_t gold, lumber;
} shopPawnValue_t;

shopPawnValue_t G_ShopPawnValue(edict_t const *item);
bool G_ShopItemBeingPawned(edict_t const *item);
bool G_DropItemOrderActive(edict_t const *carrier);
bool G_PawnItemOrderActive(edict_t const *carrier);

/* One machine's shop presentation. The displayed buyer can be automatic or an explicit Select User patron. */
typedef struct {
    edict_t *shop, *patron, *arrow, *buyer;
    uint32_t shop_spawn, patron_spawn, arrow_spawn;
    uint32_t buyer_spawn;
    bool patron_left, can_select_user, inventory_dirty;
} shopView_t;

#define SHOP_SELECT_USER_COMMAND "shopselectuser"
shopView_t *G_ViewShop(gameClient_t const *client);
void G_InvalidateShopInventory(edict_t const *unit);
bool G_ViewOwnsShopArrow(edict_t const *arrow);
void G_ClearShopView(shopView_t *view);
bool G_ShopArrowInView(uint32_t player, edict_t const *arrow);
void G_BeginShopSelectUser(edict_t *player, edict_t *shop);

#define SHOP_OPEN_DELAY 2000 // ms; 1.29.2's Goblin Merchant sold nothing until after 2 s from its creation, on Lost Temple and when made at 10 s (shop-restock.j, #1767); G_ShopPurchaseItem

#endif
