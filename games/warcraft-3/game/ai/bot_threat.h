#ifndef BOT_THREAT_H
#define BOT_THREAT_H

#include "g_local.h"

/* TownThreatened and what the captains do about a threat (ai/g_bot_threat.c, #2908, #2954, #3391). */
bool G_BotTownThreatened(player_t *);
edict_t *G_BotThreatFoe(bot_t const *bot); // the town's attacker while he lives, else NULL
void G_BotTownHit(edict_t *target, edict_t *attacker);
void G_BotThreatTick(bot_t *);
void G_BotThreatOver(bot_t *bot, edict_t const *foe); // this enemy threatens the town no more
void G_BotArmyTook(botCaptain_t const *captain); // the captain took an enemy of its own: how long it keeps to him

#endif
