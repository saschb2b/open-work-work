#ifndef UNITS_PRODUCTION_ORDER_H
#define UNITS_PRODUCTION_ORDER_H

#include "g_local.h"

/* Who has a building train, research or upgrade itself. A script's order, and the computer's, is the building's current
 * one while its triggers run. A click on Train or Research is not: it leaves the order the building has, such as a
 * tower's attack. Several buildings clicked at once keep an error to the caller (skills/train_group.c). */
typedef enum {
    PRODUCE_ORDER,
    PRODUCE_CLICK,
    PRODUCE_CLICK_QUIET,
} productionWay_t;

/* The two ends of such an order and of the Cancel button's, for skills/s_train.c, units/building_upgrade.c and
 * units/g_cancel_order.c. The first is called once the order is legal and before it pays: it raises the issued-order
 * event and runs its triggers. False when one of them took the building from its player. Else the caller looks at the
 * purse and the building again. The second runs the triggers of what the order began or cancelled, and the order is
 * over. */
bool G_ProductionOrderRuns(edict_t *producer, uint32_t id, productionWay_t way);
void G_ProductionOrderEnds(edict_t *producer, uint32_t id);

/* A whole order: true when it was taken, though its triggers may have left nothing to begin. */
bool SP_TrainUnitEx(edict_t *producer, uint32_t class_id, productionWay_t way);
bool G_QueueResearchEx(edict_t *producer, uint32_t upgrade_id, productionWay_t way);

/* skills/s_train.c: the check, the event, the payment and the queue. */
bool S_TrainOrder(edict_t *producer, uint32_t class_id, productionWay_t way);
bool S_ResearchOrder(edict_t *producer, uint32_t upgrade_id, productionWay_t way);

#endif
