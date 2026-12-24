#ifndef BOT_TREE_H
#define BOT_TREE_H

#include "g_local.h"

/* One search per HarvestWood pass, even if it has no free workers to send. */
void G_BotPrepareTrees(bot_t *bot, int32_t id);
/* Advance the cursor only for a worker actually sent to a tree. */
edict_t *G_BotNextTree(botTown_t *town);

#endif
