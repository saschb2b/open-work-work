#ifndef UNITS_HELD_ORDERS_H
#define UNITS_HELD_ORDERS_H

#include "server/game.h"
#include "core/component.h"

#define ORDER_ID_PAUSED 851973 // order id; what a unit PauseUnit or a stun holds has in 1.29.2: GetUnitCurrentOrder reads it (#1454, #3218), and the hold begins with its event (#3199, #3368)

/* What a unit does once its stun or pause is over (#3218, #3368, held_orders.c): a script's order it holds until then,
 * the "stop" a paused unit holds, the order of a computer's captain in either case, or the order of its own that a stun
 * interrupts. Added by G_HoldScriptOrder, G_HoldCaptainOrder and G_StunBegins, one a unit: a later order replaces it.
 * G_RunHeldOrder releases it as the unit is free again. It issues a held order through the script's order path, its event
 * included, and raises the event of the unit's own order again. */
typedef struct {
    component_t component;
    uint32_t order;             /* order id; 0 when `own` and the unit had none */
    uint32_t type;              /* unitOrderTargetType_t: UNIT_ORDER_TARGET_NONE, _POINT or _ENTITY */
    vec2_t point;               /* world point of a point order */
    uint32_t target;            /* edict number of a target order's widget */
    uint32_t target_spawn;      /* its spawn_time: a reused slot is not the target */
    uint32_t own;               /* bool: the unit's own order as the stun began, which goes on by itself */
} heldOrder_t;

bool G_UnitHoldsOrders(edict_t const *unit); /* stunned: a script's order waits for the stun's end */
bool G_HoldScriptOrder(edict_t *unit, uint32_t order, vec2_t const *point, edict_t *target, bool *accepted);
bool G_HoldCaptainOrder(edict_t *unit, uint32_t order, vec2_t const *point); /* true: paused or stunned, it keeps it */
heldOrder_t G_OwnOrder(edict_t const *unit); /* the order it carries out, without a component; order 0 for none */
void G_PublishOrderEvents(edict_t *unit, heldOrder_t const *order); /* its events alone; the unit's order stays */
bool G_IsOrderEvent(uint32_t type);  /* an EVENTTYPE: one of the six that G_PublishOrderEvents raises */
bool G_IsCastEvent(uint32_t type);   /* an EVENTTYPE: one of the ten from SPELL_CHANNEL to SPELL_ENDCAST */
void G_StunBegins(edict_t *unit, edict_t *source); /* after the status: by whom, NULL for Sleep and Aerial Shackles */
bool G_StunLeavesOrder(edict_t const *unit); /* as its stun ends: it goes on with its own order, a script's or a click's */
void G_UnpauseOrders(edict_t *unit); /* PauseUnit(u, false): its own order's event, unless a "stop" waits */
void G_RunHeldOrder(edict_t *unit);  /* each think of a unit neither paused nor stunned */

#endif
