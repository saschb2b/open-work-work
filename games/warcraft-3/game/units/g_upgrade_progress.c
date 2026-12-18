#include "g_local.h"
#include "units/upgrade_progress.h"

bool G_SetBuildingUpgradeProgress(edict_t *building, uint32_t percent) {
    if (!G_BuildingUpgradeActive(building) || M_IsDead(building) ||
        (building->svflags & SVF_DEADMONSTER) || G_BuildingIsUnsummoning(building)) return false;

    if (percent >= 100 && !G_UnitHasFlag(building, UNIT_FLAG_PAUSED)) return G_CompleteBuildingUpgrade(building);

    research_t *study = G_GetResearch(building);
    study->progress = study->duration * (MIN(percent, 100u) / 100.0f);
    study->started = G_Time();
    G_UpdateBuildingUpgradeAnimation(building);
    G_InvalidateUnitInfoPanel(building);
    return false;
}

bool G_ProductionHasNoScriptOrder(edict_t const *unit) {
    if (G_BuildingUpgradeActive(unit)) return true;
    edict_t const *head = unit ? unit->build : NULL;
    return head && head->inuse && (G_UnitIsResearching(head) ||
        (G_UnitHasFlag(head, UNIT_FLAG_TRAINING) && !G_HeroIsReviving(head)));
}
