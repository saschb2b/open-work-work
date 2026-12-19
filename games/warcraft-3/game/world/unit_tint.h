/* world/unit_tint.h - the colour one player sees a unit in; the world's tints and the portrait both use it. */
#ifndef WORLD_UNIT_TINT_H
#define WORLD_UNIT_TINT_H

#include "g_local.h"

/* The tint `viewer` (a player's client edict) sees `unit` in, or false when it is drawn plain. */
bool G_UnitTint(edict_t *viewer, edict_t const *unit, color32_t *out);

#endif
