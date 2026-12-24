/*
 * held_orders.c -- a stunned or paused unit's orders: a script's new ones (#3218) and its own (#3368).
 *
 * 1.29.2 (tools/parity/probes/held-orders.j, a Paladin 0.2 s into a 3 s Storm Bolt, a walking Footman under PauseUnit):
 * - A stunned unit takes every order a script gives it: the native answers true (smart at a point false, as always),
 *   no event comes, and the unit reads 851973. When the stun is over the order is issued with its event: a move walks,
 *   an attack attacks, a spell is cast. Sleep, Cyclone and Aerial Shackles hold a move the same way (#3179,
 *   hold-keeps-order.j, net-on-errands.j). What a net, Entangling Roots and Purge do: skills/s_bind.c.
 * - A paused unit refuses every order but "stop", without an event. The stop answers true and its event comes after
 *   the unpause, the unit's own order gone. Without one, its own order goes on there and raises its event again.
 * - A stun is an order of its own, 851973, with an event as it begins. Without a new order the unit's own order goes on
 *   after it and raises its event again (stun-events.j).
 * Ours refused the stunned unit's walks and spells and took the rest at once, with their events; the paused unit took
 * every order. Only a script's orders and those of a computer's captain were measured, so only their paths
 * (g_script_order.c, ai/g_bot_captain_orders.c) hold them. See docs/games/warcraft-3/held-orders.md.
 */
#include "g_local.h"
#include "skills/s_repair_site.h"
#include "units/script_order.h"

bool G_UnitHoldsOrders(edict_t const *unit) {
    return unit && !M_IsDead((edict_t *)unit) && unit_hasstatusstate(unit, WC3_STATUS_STATE_STUNNED);
}

static bool held_paused(edict_t *unit) {
    return unit && !M_IsDead(unit) && G_UnitHasFlag(unit, UNIT_FLAG_SCRIPT_PAUSED);
}

static void held_set(edict_t *unit, uint32_t order, vec2_t const *point, edict_t *target) {
    heldOrder_t *held = G_AddHeldOrder(unit);
    component_t const link = held->component;
    *held = (heldOrder_t){
        .component = link, .order = order, .point = point ? *point : (vec2_t){ 0.0f, 0.0f },
        .type = target ? UNIT_ORDER_TARGET_ENTITY : point ? UNIT_ORDER_TARGET_POINT : UNIT_ORDER_TARGET_NONE,
        .target = target ? target->s.number : 0, .target_spawn = target ? target->spawn_time : 0,
    };
}

/* Whether the hold answers the order: a stunned unit keeps it for later, a paused one refuses it or keeps a stop. An
 * order without an id or at a widget that is gone goes the ordinary way, which refuses it. */
bool G_HoldScriptOrder(edict_t *unit, uint32_t order, vec2_t const *point, edict_t *target, bool *accepted) {
    bool const paused = held_paused(unit);
    if (!order || (target && !target->inuse) || (!paused && !G_UnitHoldsOrders(unit))) return false;
    *accepted = !paused || (order == G_OrderId("stop") && !point && !target);
    if (*accepted) held_set(unit, order, point, target);
    return true;
}

/* A captain's order to one of its group, which unlike a script's waits for the end of a pause too: 1.29.2 gathered a paused
 * Footman with the others and raised his AImove as the pause ended, in the place of the off order (ai-gather-held.j, scene 2).
 * Ours gave it to the paused unit at once and lost a stunned one's. False for a unit that is free to take it now. */
bool G_HoldCaptainOrder(edict_t *unit, uint32_t order, vec2_t const *point) {
    if (!held_paused(unit) && !G_UnitHoldsOrders(unit)) return false;
    held_set(unit, order, point, NULL);
    return true;
}

heldOrder_t G_OwnOrder(edict_t const *unit) {
    heldOrder_t own = { .order = G_GetCurrentOrderId(unit), .own = true };
    edict_t const *target = own.order ? G_GetIssuedOrderTarget(unit) : NULL;
    if (own.order && G_GetIssuedOrderPoint(unit, &own.point)) own.type = UNIT_ORDER_TARGET_POINT;
    if (target) own.type = UNIT_ORDER_TARGET_ENTITY, own.target = target->s.number, own.target_spawn = target->spawn_time;
    return own;
}

/* The widget the order is at, NULL when it is gone. */
static edict_t *held_target(heldOrder_t const *held) {
    edict_t *target = held->type == UNIT_ORDER_TARGET_ENTITY && held->target < globals.num_edicts ?
        globals.edicts + held->target : NULL;
    return target && target->inuse && target->spawn_time == held->target_spawn ? target : NULL;
}

void G_PublishOrderEvents(edict_t *unit, heldOrder_t const *order) {
    bool const aimed = order->type == UNIT_ORDER_TARGET_ENTITY;
    if (order->type == UNIT_ORDER_TARGET_POINT) {
        G_PublishPointOrderEvents(unit, order->order, &order->point);
        return;
    }
    edict_t *target = held_target(order);
    G_PublishEventWithValue(unit, aimed ? EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER : EVENT_PLAYER_UNIT_ISSUED_ORDER, target,
                            (int32_t)order->order);
    G_PublishEventWithValue(unit, aimed ? EVENT_UNIT_ISSUED_TARGET_ORDER : EVENT_UNIT_ISSUED_ORDER, target,
                            (int32_t)order->order);
}

bool G_IsOrderEvent(uint32_t type) {
    return (type >= EVENT_PLAYER_UNIT_ISSUED_ORDER && type <= EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER) ||
        (type >= EVENT_UNIT_ISSUED_ORDER && type <= EVENT_UNIT_ISSUED_TARGET_ORDER);
}

bool G_IsCastEvent(uint32_t type) {
    return (type >= EVENT_PLAYER_UNIT_SPELL_CHANNEL && type <= EVENT_PLAYER_UNIT_SPELL_ENDCAST) ||
        (type >= EVENT_UNIT_SPELL_CHANNEL && type <= EVENT_UNIT_SPELL_ENDCAST);
}

/* The unit goes on with its own order, whose event comes again: a walk's, a fight's, a worker's. A patrol's does not
 * (stun-events.j, scenes 20 and 22). An order without a target ends at once, so none goes on. */
static void held_goes_on(edict_t *unit, heldOrder_t const *own) {
    if (own->type != UNIT_ORDER_TARGET_NONE && own->order != G_OrderId("patrol")) G_PublishOrderEvents(unit, own);
}

/* Fix (#3368): ours raised no event when a stun began and none for the order that went on afterwards. 1.29.2 raises one
 * inside the spell, at the unit that stuns: before a Storm Bolt's damage, after a War Stomp's. Sleep and Aerial Shackles
 * have no such unit (`source` NULL): theirs is at (0, 0), as PauseUnit's. A stun during another raises none. */
void G_StunBegins(edict_t *unit, edict_t *source) {
    if (!G_UnitHoldsOrders(unit) || G_GetHeldOrder(unit)) return;
    S_HoldEndsRepair(unit);
    heldOrder_t *held = G_AddHeldOrder(unit);
    component_t const link = held->component;
    *held = G_OwnOrder(unit), held->component = link;
    G_PublishOrderEvents(unit, &(heldOrder_t){
        .order = ORDER_ID_PAUSED, .type = source ? UNIT_ORDER_TARGET_ENTITY : UNIT_ORDER_TARGET_POINT,
        .target = source ? source->s.number : 0, .target_spawn = source ? source->spawn_time : 0,
    });
    G_RunEventsNow();
}

bool G_StunLeavesOrder(edict_t const *unit) {
    heldOrder_t const *held = G_GetHeldOrder(unit);
    return held && (held->order || G_GetCurrentOrderId(unit));
}

/* The unpause raises the event of the order the unit goes on with, after the script (the move's, measured). A held
 * stop takes its place in the unit's next think, and a stun that lasts longer raises it at its own end. */
void G_UnpauseOrders(edict_t *unit) {
    heldOrder_t const own = G_OwnOrder(unit);
    if (!G_GetHeldOrder(unit)) held_goes_on(unit, &own);
}

/* Whether the unit still has the order it was stunned in. One that a click gave it since has had its event. */
static bool held_unchanged(heldOrder_t const *held, heldOrder_t const *own) {
    return held->order == own->order && held->type == own->type && held->target == own->target &&
        held->target_spawn == own->target_spawn && Vector2_distance(&held->point, &own->point) == 0.0f;
}

void G_RunHeldOrder(edict_t *unit) {
    heldOrder_t const *found = G_GetHeldOrder(unit);
    if (!found || G_UnitHasFlag(unit, UNIT_FLAG_PAUSED) || G_UnitHoldsOrders(unit)) return;
    heldOrder_t const held = *found, own = G_OwnOrder(unit);
    bool construction;
    G_FreeHeldOrder(unit);
    if (M_IsDead(unit)) return;
    edict_t *target = held_target(&held);
    if (held.own && held_unchanged(&held, &own)) held_goes_on(unit, &own);
    else if (held.own) return;
    else if (held.type == UNIT_ORDER_TARGET_NONE) G_ScriptImmediateOrder(unit, held.order);
    else if (held.type == UNIT_ORDER_TARGET_POINT) G_ScriptPointOrder(unit, held.order, &held.point, &construction);
    else if (target) G_ScriptTargetOrder(unit, held.order, target);
    G_RunEventsNow(); /* its triggers run with it, as a script's order's do inside the native (api_order_result) */
}
