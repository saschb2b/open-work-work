#ifndef PLAYER_CHAT_SQUELCH_H
#define PLAYER_CHAT_SQUELCH_H

/* What a player hides of the others' chat (player/chat_squelch.c): /squelch and its kin, which 1.29.2 reads out of a
 * chat line before it is sent (#2969), the names muted for good and whose chat a machine shows at all (#2970). */
#include "g_local.h"

/* The values of the client's cl_chat_from, whose choices are opt_chat_from (common/options_controls.h). */
typedef enum {
    CHAT_FROM_ALL,
    CHAT_FROM_ALLIES, /* an observer's are the observers */
    CHAT_FROM_NOBODY,
} chatFrom_t;

bool G_ChatSlashCommand(edict_t *ent, cstring_t text); /* the line was a command: no one gets it, no trigger hears it */
void G_ChatMuteCommand(edict_t *ent, uint32_t argc, cstring_t argv[]);
void G_SetChatFrom(edict_t const *clent, int32_t from);
uint32_t G_ChatHiddenMachines(gameClient_t const *viewer, gameClient_t const *sender);
bool G_SignalsHidden(gameClient_t const *viewer, gameClient_t const *sender); /* its minimap signals */

#endif
