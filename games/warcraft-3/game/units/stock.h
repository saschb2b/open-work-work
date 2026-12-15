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

#define SHOP_OPEN_DELAY 2000 // ms; 1.29.2's Goblin Merchant sold nothing until after 2 s from its creation, on Lost Temple and when made at 10 s (shop-restock.j, #1767); G_ShopPurchaseItem

#endif
