#ifndef SELECTION_FOCUS_H
#define SELECTION_FOCUS_H

#include "g_local.h"

/* Which selected unit stays the active one, with its card and portrait, as the selection changes
 * (player/selection_focus.c). */
void G_FocusAddedUnit(gameClient_t *client, edict_t *ent);
edict_t *G_FocusNewSelection(gameClient_t *client, edict_t *kept, edict_t *added);

#endif
