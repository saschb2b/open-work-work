#ifndef BOT_TREE_H
#define BOT_TREE_H

#include "g_local.h"

/* The next tree for a worker sent by HarvestWood, or NULL when the town has none in reach. */
edict_t *G_BotNextTree(botTown_t *town);

#endif
