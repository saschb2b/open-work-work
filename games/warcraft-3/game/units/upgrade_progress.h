#ifndef UNITS_UPGRADE_PROGRESS_H
#define UNITS_UPGRADE_PROGRESS_H

#include "server/game.h"

bool G_CompleteBuildingUpgrade(edict_t *building);
bool G_SetBuildingUpgradeProgress(edict_t *building, uint32_t percent);

#endif
