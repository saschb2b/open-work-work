#ifndef UNITS_EFFECT_DRAW_H
#define UNITS_EFFECT_DRAW_H

#include "g_local.h"

/* Preserve the colour of point effects in the recipient's model presentation. */
void G_CustomizeEffectBoundary(edict_t const *entity, entityState_t *state);

#endif
