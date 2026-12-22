#ifndef BOT_ROUTE_H
#define BOT_ROUTE_H

#include "g_local.h"

/* Scratch for one town search. The caller frees it with gi.MemFree after trying its candidates. */
typedef struct botRoutes_s botRoutes_t;

botRoutes_t *G_BotRoutes(vec2_t center, botTown_t const *town);
bool G_BotSiteRoute(botRoutes_t *routes, vec2_t site);
int32_t G_BotTreeRoute(botRoutes_t *routes, edict_t const *tree);

#define BOT_WALK_POPS 5000 // queue pops; how long 1.29.2 looks for the way from a unit to a hall or the captain (0xac207b)

/* A way across the map, from a unit to where the computer stands (ai/g_bot_enemy.c). The search begins at the unit. */
typedef struct {
    edict_t const *to; /* the unit asked about */
    edict_t const *hall; /* the computer's hall the way ends at, or NULL for one that ends at `from` */
    vec2_t from; /* the attack captain's place */
    uint32_t limit; /* queue pops left, BOT_WALK_POPS for the first way of a question; every way lowers it for the next */
} botWalk_t;

int32_t G_BotWalk(botWalk_t *walk);
void G_BotForgetWalks(void);

#endif
