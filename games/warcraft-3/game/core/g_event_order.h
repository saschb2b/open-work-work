/*
 * g_event_order.h - reordering the pending event queue (core/g_event_order.c): an order's own issued event goes
 * ahead of the events its ability published while carrying it out (docs/games/warcraft-3/issued-target-order-events.md).
 */
#ifndef G_EVENT_ORDER_H
#define G_EVENT_ORDER_H

#include <stdint.h>

void G_RaiseQueuedEvents(uint32_t mark, uint32_t from);

#endif
