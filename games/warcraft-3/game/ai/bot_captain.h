#ifndef BOT_CAPTAIN_H
#define BOT_CAPTAIN_H

#include "g_local.h"

/* A computer's captains, between the sources that share one. The natives' entry points are in g_local.h. */

/* ai/g_bot_assault.c: who they lead */
void G_BotCaptainDrop(botCaptain_t *captain, uint32_t index);
void G_BotCaptainPrune(bot_t *bot);

/* ai/g_bot_captain_home.c: where they are at home */
void G_BotTownHome(bot_t *bot);

/* ai/g_bot_captain_walk.c: where the attack captain is, and the orders its group gets with its walk */
void G_BotCaptainWalk(bot_t *bot);
bool G_BotCaptainHasFoe(botCaptain_t const *captain);
bool G_BotCaptainNear(botCaptain_t const *captain, edict_t const *foe);
void G_BotCaptainSetOut(botCaptain_t *captain, vec2_t const *goal, edict_t *target);
void G_BotCaptainSend(bot_t *bot, vec2_t const *goal, edict_t *target);
void G_BotCaptainReturn(bot_t *bot, edict_t *const *returning, botCaptainState_t state);
void G_BotCaptainCall(botCaptain_t *captain, edict_t *unit);

/* ai/g_bot_home.c */
void G_BotHomeTaken(edict_t const *unit);

#endif
