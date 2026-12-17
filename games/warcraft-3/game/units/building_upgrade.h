#ifndef UNITS_BUILDING_UPGRADE_H
#define UNITS_BUILDING_UPGRADE_H

#include "g_local.h"

/* Parameters for starting one in-place building upgrade (units/g_building.c). When quiet is true, the caller owns
 * error reporting and HUD refresh across a multi-selected subgroup so batch upgrades emit one refresh and stay silent
 * on partial affordability (issue #2757). */
typedef struct {
    edict_t *building;
    uint32_t unit_id;
    bool quiet;
    buildCommandState_t *state; /* optional failure state output */
    string_t reason;            /* optional failure reason output */
    uint32_t reason_size;
} buildingUpgradeStartParams_t;

bool G_TryStartBuildingUpgrade(buildingUpgradeStartParams_t const *params);
void G_StopBuildingUpgradeQuiet(edict_t *building, bool refund);
void G_RefreshBuildingUpgradeUI(uint32_t player);

#endif
