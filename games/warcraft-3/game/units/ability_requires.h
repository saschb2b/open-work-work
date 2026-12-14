/* units/ability_requires.h - an ability's research requirement as its profile authors it (#2224): g_building.c's
 * research gate (G_UnitAbilityResearchAvailable) asks it for each upgrade a unit uses. */
#ifndef UNITS_ABILITY_REQUIRES_H
#define UNITS_ABILITY_REQUIRES_H

#include "g_local.h"

bool G_AbilityRequiresUpgrade(uint32_t ability_id, uint32_t upgrade_id, int32_t *level);

#endif
