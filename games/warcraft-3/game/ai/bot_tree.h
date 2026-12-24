#ifndef BOT_TREE_H
#define BOT_TREE_H

#include "g_local.h"

/* The trees round a town's hall, or round a Wisp that looks for its next one (skills/s_wisp_trees.c). */
typedef struct {
    vec2_t at;
    float range; /* world units to a tree's centre */
    edict_t const *except; /* the Wisp that asks, or NULL: the tree it works on itself counts */
} treesNear_t;

edict_t **G_TreesNear(treesNear_t const *query, uint32_t *count);

/* One search per HarvestWood pass, even if it has no free workers to send. */
void G_BotPrepareTrees(bot_t *bot, int32_t id);
/* Advance the cursor only for a worker actually sent to a tree. */
edict_t *G_BotNextTree(botTown_t *town);
edict_t *G_BotWorkerTree(edict_t *unit); // ai/g_bot.c

#endif
