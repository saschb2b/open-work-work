/* g_create_structure.c: where a script puts a structure, new (G_PlaceCreatedStructure, g_local.h) or standing (#3143). */
#ifndef UNITS_CREATE_STRUCTURE_H
#define UNITS_CREATE_STRUCTURE_H

#include "g_local.h"

/* A place a script asks for, brought to the map's edge when it lies outside. */
vec2_t G_InsideWorld(vec2_t at);
/* SetUnitPosition's place for a unit whose type has a path texture; false: it has none. The unit stays where it is and
 * its footprint is off the ground: the caller moves it and bakes the ground. */
bool G_PlaceMovedStructure(edict_t *unit, vec2_t *point);

#endif
