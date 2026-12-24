#ifndef PLAYER_CHAT_SQUELCH_H
#define PLAYER_CHAT_SQUELCH_H

/* What 1.29.2 reads out of a chat line before it is sent: /squelch and its kin (player/chat_squelch.c, #2969). */
#include "g_local.h"

bool G_ChatSlashCommand(edict_t *ent, cstring_t text); /* the line was a command: no one gets it, no trigger hears it */
bool G_ChatSquelched(gameClient_t const *viewer, gameClient_t const *sender); /* its lines stay off that screen */
bool G_SignalsHidden(gameClient_t const *viewer, gameClient_t const *sender); /* and its minimap signals */

#endif
