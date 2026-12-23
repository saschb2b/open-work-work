/* skills/train_group.c - multi-selected building training and research dispatch.
 * Retail 1.29.2 orders multi-selected producers in the focused subgroup shortest-queue first
 * (preserving selection order on ties): Train queues one unit at each eligible producer, while
 * Research queues once at the single shortest-queue producer. */
#include "skills/train_group.h"

static uint32_t G_CollectSortedProducers(gameClient_t *client, edict_t *main, uint32_t id,
                                         bool research, edict_t **out, uint32_t max_out) {
    edict_t *ordered[WC3_SELECTION_MAX];
    uint32_t count, out_count = 0;

    if (!client || !main || !out || !max_out) return 0;
    count = G_GetOrderedSelectedUnits(client, ordered, WC3_SELECTION_MAX);
    FOR_LOOP(i, count) {
        edict_t *ent = ordered[i];
        if (ent->class_id != main->class_id || !G_UnitCanSpendResources(client, ent)) continue;
        if (research ? !G_ProducerCanResearch(ent, id) : !G_ProducerCanTrain(ent, id)) continue;
        if (out_count < max_out) out[out_count++] = ent;
    }
    /* Stable insertion sort by queue length ascending so ties keep selection order. */
    for (uint32_t i = 1; i < out_count; i++) {
        edict_t *key = out[i];
        uint32_t const key_len = G_ProductionQueueCount(key);
        uint32_t j = i;
        while (j > 0 && G_ProductionQueueCount(out[j - 1]) > key_len) {
            out[j] = out[j - 1];
            j--;
        }
        out[j] = key;
    }
    return out_count;
}

/* Queue one unit at each eligible building in the focused subgroup, shortest queue first.
 * Old behavior called SP_TrainUnit only on G_GetMainSelectedUnit(client). */
bool G_TrainSelectedGroup(edict_t *clent, edict_t *producer, uint32_t class_id) {
    gameClient_t *client = clent ? clent->client : NULL;
    edict_t *producers[WC3_SELECTION_MAX], *best_fail = NULL;
    uint32_t count, trained = 0;

    if (!client || !producer || !class_id) return false;
    count = G_CollectSortedProducers(client, producer, class_id, false, producers, WC3_SELECTION_MAX);
    if (!count) return SP_TrainUnitEx(producer, class_id, PRODUCE_CLICK);
    if (count == 1) return SP_TrainUnitEx(producers[0], class_id, PRODUCE_CLICK);

    FOR_LOOP(i, count) {
        bool const has_room = G_ProductionQueueCount(producers[i]) < MAX_BUILD_QUEUE;
        if (SP_TrainUnitEx(producers[i], class_id, PRODUCE_CLICK_QUIET)) trained++;
        else if (!best_fail && has_room) best_fail = producers[i];
    }
    if (!trained) SP_TrainUnitEx(best_fail ? best_fail : producers[0], class_id, PRODUCE_CLICK);
    return trained > 0;
}

/* Queue research once at the shortest-queue eligible building in the focused subgroup.
 * Old behavior queued research only at G_GetMainSelectedUnit(client) even when another
 * selected building of the same type was idle or had a shorter queue. */
bool G_ResearchSelectedGroup(edict_t *clent, edict_t *producer, uint32_t upgrade_id) {
    gameClient_t *client = clent ? clent->client : NULL;
    edict_t *producers[WC3_SELECTION_MAX], *best_fail = NULL;
    uint32_t count;

    if (!client || !producer || !upgrade_id) return false;
    count = G_CollectSortedProducers(client, producer, upgrade_id, true, producers, WC3_SELECTION_MAX);
    if (!count) return G_QueueResearchEx(producer, upgrade_id, PRODUCE_CLICK);
    if (count == 1) return G_QueueResearchEx(producers[0], upgrade_id, PRODUCE_CLICK);

    FOR_LOOP(i, count) {
        bool const has_room = G_ProductionQueueCount(producers[i]) < MAX_BUILD_QUEUE;
        if (G_QueueResearchEx(producers[i], upgrade_id, PRODUCE_CLICK_QUIET)) return true;
        if (!best_fail && has_room) best_fail = producers[i];
    }
    G_QueueResearchEx(best_fail ? best_fail : producers[0], upgrade_id, PRODUCE_CLICK);
    return false;
}
