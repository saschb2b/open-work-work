#ifndef G_FOOTPRINT_H
#define G_FOOTPRINT_H
#include "../g_local.h"

/* World bounds of the pathing cells occupied by a unit at this point, shared by placement and combat. */
box2_t G_FootprintBox(vec2_t const *point, float collision);

#endif
