#ifndef WC3_DEATH_TIMING_H
#define WC3_DEATH_TIMING_H

#include "g_local.h"

#define UNIT_MIN_LIFE 0.405f // life points; both script writes and damage kill a unit at or below this remainder

void G_StartAuthoredUnitDeath(edict_t *unit);
bool G_UnitHasAuthoredDeath(edict_t const *unit);

#endif
