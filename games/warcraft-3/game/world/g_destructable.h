#ifndef G_DESTRUCTABLE_H
#define G_DESTRUCTABLE_H

#include "g_local.h"

bool G_IsBoundaryDestructable(edict_t const *ent);
void G_SetDestructableMaxLife(edict_t *ent, float max);

#endif
