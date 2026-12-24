#include "units/production_order.h"

/* 1.29.2 raises the issued-order event of every accepted production order, a player's click and a script's alike, and
 * pays after it. A trigger that takes the gold, removes the building or has it train something else leaves the order
 * without effect, though the native still answers true; a second order for the same unit pays for both
 * (tools/parity/probes/input-production-orders.txt, order-event-purse.j). Ours raised it for a script's order alone,
 * with the cost gone and the training begun, so a map that watches what a player trains or upgrades saw no click. */
bool G_ProductionOrderRuns(edict_t *producer, uint32_t id, productionWay_t way) {
    uint32_t const spawn = producer->spawn_time, owner = producer->s.player;
    if (way == PRODUCE_ORDER) G_PublishIssuedImmediateOrder(producer, id, owner, NULL);
    else {
        G_PublishEventWithValue(producer, EVENT_PLAYER_UNIT_ISSUED_ORDER, NULL, (int32_t)id);
        G_PublishEventWithValue(producer, EVENT_UNIT_ISSUED_ORDER, NULL, (int32_t)id);
    }
    G_RunEventsNow();
    return producer->inuse && producer->spawn_time == spawn && producer->s.player == owner &&
        !G_IsDeferredFree(producer) && !M_IsDead(producer);
}

/* 1.29.2's TRAIN_START, RESEARCH_START, UPGRADE_START and cancel events read a script's order as the current one, and
 * the native returns with none. One that a trigger gave the building in between is its own. */
void G_ProductionOrderEnds(edict_t *producer, uint32_t id) {
    G_RunEventsNow();
    if (producer->inuse && G_GetCurrentOrderId(producer) == id) G_EndCurrentOrder(producer);
}

bool SP_TrainUnitEx(edict_t *producer, uint32_t class_id, productionWay_t way) {
    if (!S_TrainOrder(producer, class_id, way)) return false;
    G_ProductionOrderEnds(producer, class_id);
    return true;
}

bool G_QueueResearchEx(edict_t *producer, uint32_t upgrade_id, productionWay_t way) {
    if (!S_ResearchOrder(producer, upgrade_id, way)) return false;
    G_ProductionOrderEnds(producer, upgrade_id);
    return true;
}

bool SP_TrainUnit(edict_t *producer, uint32_t class_id) { return SP_TrainUnitEx(producer, class_id, PRODUCE_ORDER); }

bool G_QueueResearch(edict_t *producer, uint32_t upgrade_id) { return G_QueueResearchEx(producer, upgrade_id, PRODUCE_ORDER); }
