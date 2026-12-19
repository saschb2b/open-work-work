#ifndef UNITS_EFFECT_DRAW_H
#define UNITS_EFFECT_DRAW_H

#include "g_local.h"

/* Preserve the colour of point effects in the recipient's model presentation. */
void G_CustomizeEffectBoundary(edict_t const *entity, entityState_t *state);

/* Whether the unit of this snapshot asks for its ring at water level. */
bool G_UnitRingOnWater(edict_t const *unit, entityState_t const *state);

/* Give state the size and place of the art that effect is on its unit; other entities keep theirs. */
void G_PoseAttachedEffect(edict_t const *effect, entityState_t *state);

#endif
