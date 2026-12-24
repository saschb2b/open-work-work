#ifndef BOT_EXPANSION_H
#define BOT_EXPANSION_H

#include "g_local.h"

/* Whether a town can work the mine (ai/g_bot_expansion.c). */
bool G_BotTownReaches(botTown_t const *town, edict_t const *mine);

#endif
