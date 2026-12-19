#ifndef WC3_DEATH_TIMING_H
#define WC3_DEATH_TIMING_H

#include "g_local.h"

#define UNIT_MIN_LIFE 0.405f // life points; both script writes and damage kill a unit at or below this remainder

void G_StartAuthoredUnitDeath(edict_t *unit);
bool G_UnitHasAuthoredDeath(edict_t const *unit);
bool G_ModelHasAnimations(uint32_t modelindex);
bool G_UnitLacksDeathClip(edict_t const *unit);
void G_PlayDeathSpell(edict_t *unit);
void G_UnitDeathClearActiveState(edict_t *unit);
bool G_UnitBlowsUp(edict_t const *unit);
bool G_ArmArtilleryBlast(edict_t *victim);
void G_DisarmArtilleryBlast(edict_t *victim, uint32_t serial);

#endif
