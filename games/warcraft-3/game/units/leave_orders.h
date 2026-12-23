#ifndef WC3_LEAVE_ORDERS_H
#define WC3_LEAVE_ORDERS_H

#include "g_local.h"

/* The off orders of Defend and Immolation that 1.29.2 issues as their unit goes out of play, is switched off or changes
 * its type (leave_orders.c, docs/games/warcraft-3/issued-target-order-events.md#off-orders-as-a-unit-goes). */

#define LEAVE_TOGGLES 2 // toggles with such an off order, Defend's and Immolation's; the most a unit has at a time

/* One such toggle of the unit: its rawcode and the off order it answers. */
typedef struct {
    uint32_t code;
    cstring_t order;
} leaveToggle_t;

uint32_t G_LeaveToggles(edict_t *unit, leaveToggle_t *out); // the unit's own, at most LEAVE_TOGGLES; how many
uint32_t G_PublishLeaveOrders(edict_t *unit); // the off orders, the toggles in place; how many
uint32_t G_RemoveLeaveToggles(edict_t *unit); // takes the toggles away, then issues their off orders; how many
uint32_t G_RemoveLeaveToggle(edict_t *unit, uint32_t code); // UnitRemoveAbility of one: 1 when it issued, else 0
void G_PublishLostToggles(edict_t *unit, leaveToggle_t const *had, uint32_t n); // those a change of type took
bool G_LeaveOrderEvent(EVENTTYPE type, int32_t order_id); // an order event that runs for a unit RemoveUnit queued

#endif
