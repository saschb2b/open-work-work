#include "g_local.h"
#include "units/bare_order.h"
#include "units/production_order.h"

static bool cancel_item(edict_t *self) {
    uint32_t const count = G_ProductionQueueCount(self);
    if (G_GetConstruction(self)) return G_CancelStructureConstruction(self);
    if (G_BuildingUpgradeActive(self)) return G_CancelBuildingUpgrade(self);
    return !count || G_CancelTrainingQueueItem(self, count - 1, true);
}

/* The Cancel button's order (851976) on a structure, clicked or issued by a script. 1.29.2 answers true and cancels what
 * the button would (tools/parity/probes/econ-production.j, #1677): a construction site is refunded and removed (#700), an
 * upgrade gives 75% back, a training or researching building drops the last item of its queue with a full refund. The
 * engine took it only on a construction site. An idle producer (the probe's Lumber Mill) takes it and does nothing;
 * fix (#3096): all of them raise the issued event first, which ours left out, and a building that produces nothing, a
 * Farm, an Orc Burrow or a shop, refuses it (order-bare.j), which ours took. Units other than structures refuse it. */
bool G_IssueCancelOrder(edict_t *self) {
    bool const site = G_GetConstruction(self) != NULL;
    if (!site && !G_UnitIsStructure(self)) return false;
    if (!site && !G_BuildingUpgradeActive(self) && !G_ProductionQueueCount(self) && !G_UnitProduces(self)) return false;
    bool const done = !G_ProductionOrderRuns(self, ORDER_ID_CANCEL, PRODUCE_ORDER) || cancel_item(self);
    G_ProductionOrderEnds(self, ORDER_ID_CANCEL);
    return done;
}
