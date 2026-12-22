#ifndef UNITS_EFFECT_DRAW_H
#define UNITS_EFFECT_DRAW_H

#include "g_local.h"

/* Preserve the colour of point effects in the recipient's model presentation. */
void G_CustomizeEffectBoundary(edict_t const *entity, entityState_t *state);

/* Tell the viewer where the unit's selection ring lies: in the air, on the water or on the ground. */
void G_CustomizeRing(edict_t const *unit, entityState_t *state);

/* Where the client draws the unit's model, which is not on the unit's position for every footprint. */
vec3_t G_UnitDrawPlace(edict_t const *unit);

/* Give state the size and place of the art that effect is on its unit; other entities keep theirs. */
void G_PoseAttachedEffect(edict_t const *effect, entityState_t *state);

#endif
