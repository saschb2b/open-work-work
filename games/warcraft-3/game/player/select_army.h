#ifndef PLAYER_SELECT_ARMY_H
#define PLAYER_SELECT_ARMY_H

/* "cmd selectarmy": one key for a player's whole army (player/select_army.c, docs/games/warcraft-3/army-key.md).
 * Neither 1.29.2 nor Reforged has one, and no key is bound to it until a player chooses one. */

#include "g_local.h"

#define WC3_UNIT_TYPE_SAPPER 17 // handle value; UNIT_TYPE_SAPPER; Goblin Sappers, who fight without a weapon

bool G_UnitIsArmy(edict_t const *unit);
void G_SelectArmy(edict_t *clent);

#endif
