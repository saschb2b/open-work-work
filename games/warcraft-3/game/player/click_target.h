#ifndef CLICK_TARGET_H
#define CLICK_TARGET_H

#include "g_local.h"

/* The entity a player's click names by number, or NULL when it is not in that player's snapshot
 * (player/g_click_target.c, #2208). */
edict_t *G_ClickTarget(gameClient_t const *client, uint32_t number);

#endif
