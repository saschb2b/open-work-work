#ifndef BOT_MASTER_H
#define BOT_MASTER_H

#include "g_local.h"

/* The script a melee computer plays when its map asks for that one (ai/g_bot_master.c). */
cstring_t G_BotMeleeScript(player_t const *player, cstring_t script);
/* What the engine does otherwise for ours than for one of 1.29.2's: HarvestWood's trees (ai/g_bot_tree.c). */
bool G_BotPlaysOurScript(bot_t const *bot);

#endif
