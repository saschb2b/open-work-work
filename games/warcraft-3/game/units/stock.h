/* units/stock.h - shop merchandise declarations of units/g_stock.c that one domain needs (the rest are in
 * g_local.h until they move). */
#ifndef UNITS_STOCK_H
#define UNITS_STOCK_H

#include "g_local.h"

/* Whether `client`'s command card lists `shop`'s merchandise: any open shop does, whoever owns it (#1875). Buying is
 * G_CanUseItemShop/G_CanUseUnitShop. */
bool G_ShopShowsMerchandise(gameClient_t *client, edict_t const *shop);

#endif
