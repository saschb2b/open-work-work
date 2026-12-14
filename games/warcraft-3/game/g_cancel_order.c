#include "g_local.h"

/* The Cancel button's order (851976) on a structure, issued by a script. 1.29.2 answers true on any structure and
 * cancels what the button would (tools/parity/probes/econ-production.j, #1677): a construction site is refunded and
 * removed (#700), an upgrade gives 75% back, a training or researching building drops the last item of its queue
 * with a full refund, and an idle building (the probe's Lumber Mill) takes the order and does nothing. The engine
 * took it only on a construction site. Units other than structures are unmeasured and still refuse it. */
bool G_IssueCancelOrder(edict_t *self) {
    uint32_t count;
    if (G_GetConstruction(self)) return G_CancelStructureConstruction(self);
    if (!G_UnitIsStructure(self)) return false;
    if (G_BuildingUpgradeActive(self)) return G_CancelBuildingUpgrade(self);
    count = G_ProductionQueueCount(self);
    return !count || G_CancelTrainingQueueItem(self, count - 1, true);
}
