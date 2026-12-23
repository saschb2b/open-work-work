#ifndef CALL_FOR_HELP_H
#define CALL_FOR_HELP_H

#include "g_local.h"

/* A unit hit by an enemy calls for help (units/g_ai.c). Its own and its allies' idle units near it answer by themselves
 * (G_UnitCallForHelp), a computer's captains for the town (G_BotTownHit in ai/g_bot_threat.c). */
bool G_PlayerAnswersCall(uint32_t owner, uint32_t helper); // whether `helper`'s units come to a call of `owner`'s
bool G_UnitCallsForHelp(edict_t *victim, edict_t *attacker); // whether it calls at this hit; a yes counts as its call

#endif
