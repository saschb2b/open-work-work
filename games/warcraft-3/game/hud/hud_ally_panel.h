#ifndef HUD_ALLY_PANEL_H
#define HUD_ALLY_PANEL_H

#include "hud_local.h"

/* An ally's gold, lumber, food and upkeep in the panel of one of its buildings (hud_ally_panel.c). */
bool HUD_WriteAllyResources(edict_t const *unit, gameClient_t const *viewer);   /* false: not for this player */
uint32_t HUD_AllyResourcesKey(edict_t const *unit, gameClient_t const *viewer); /* changes with what it says, 0 for none */

#endif
