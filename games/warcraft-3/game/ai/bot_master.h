#ifndef BOT_MASTER_H
#define BOT_MASTER_H

#include "g_local.h"

/* The script a melee computer plays when its map asks for that one (ai/g_bot_master.c). */
cstring_t G_BotMeleeScript(player_t const *player, cstring_t script);

#endif
