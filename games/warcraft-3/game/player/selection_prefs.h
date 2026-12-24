#ifndef PLAYER_SELECTION_PREFS_H
#define PLAYER_SELECTION_PREFS_H

/* What each player chose for selecting units (player/selection_prefs.c): how many one selection holds
 * ("userinfo cl_selection_limit", docs/games/warcraft-3/selection-limit.md) and whether a drag box over an army leaves
 * its workers out ("userinfo cl_box_army", docs/games/warcraft-3/selection-rules.md). G_UserinfoCommand
 * (hud/hud_game_timer.c) sets them. */

#include "g_local.h"

#define WC3_SELECTION_CLASSIC 12 // units; 1.29.2's selection, the smaller of the two that have a layout in the panel

uint32_t G_SelectionLimit(gameClient_t const *client);
void G_SetSelectionLimit(edict_t const *clent, int32_t units);
bool G_BoxLeavesWorkers(gameClient_t const *client);
void G_SetBoxArmy(edict_t const *clent, bool on);

#endif
