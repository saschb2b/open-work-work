#ifndef BOT_ROUTE_H
#define BOT_ROUTE_H

#include "g_local.h"

/* Scratch for one town search. The caller frees it with gi.MemFree after trying its candidates. */
typedef struct botRoutes_s botRoutes_t;

botRoutes_t *G_BotRoutes(vec2_t center, botTown_t const *town);
bool G_BotSiteRoute(botRoutes_t *routes, vec2_t site);
int32_t G_BotTreeRoute(botRoutes_t *routes, edict_t const *tree);

#endif
