/* A unit that sends itself aboard a transport which can come for it (#3002, #3327): a Goblin Zeppelin or a ship, which
 * move and have Load. In 1.29.2 the unit keeps its `smart` or `board` order and only walks up to FollowRange, as a
 * follower does, while the transport raises `load` orders of its own at whichever unit waits nearest, one after the other
 * (tools/parity/probes/zeppelin-fetch.j, ship-fetch.j; docs/games/warcraft-3/transport-script-orders.md). Ours left
 * the transport where it was, and the unit walked all the way and kept its order inside. */
#include <float.h>

#include "s_cargo_query.h"
#include "s_cargo_load.h"

#define BZ_ALOA MAKEFOURCC('A','l','o','a')

/* The order a transport interrupts to fetch a unit, to go on with it afterwards. No name: none that it goes on with. */
typedef struct {
    cstring_t name;
    unitOrderTargetType_t type;
    edict_t *target;
    vec2_t point;
} fetchOrder_t;

/* The transport is taking an order of its own from here, which does not send away those that wait. */
static bool fetching;

/* A transport's entry while units wait for it (cargo_fetch_think): its owner is the transport, its target the unit the
 * transport's own `load` is after. */
static edict_t *fetch_entry(edict_t const *transport) {
    FILTER_EDICTS(entry, entry->inuse && entry->owner == transport && entry->think == cargo_fetch_think) return entry;
    return NULL;
}

/* The orders are the whole of a waiting unit's state: any other order ends its wait. */
static bool fetch_follows(edict_t const *unit, edict_t const *transport) {
    if (!(unit->svflags & SVF_MONSTER) || !unit->orders || unit->orders->follow_target != transport ||
        unit->orders->follow_target_spawn_time != transport->spawn_time) return false;
    uint32_t const order = G_GetCurrentOrderId(unit);
    return order == G_OrderId("smart") || order == G_OrderId("board");
}

static bool fetch_waits(edict_t *unit, edict_t *transport) {
    return fetch_follows(unit, transport) && S_CargoBoardTargetValid(unit, transport);
}

static edict_t *fetch_nearest(edict_t *transport) {
    edict_t *best = NULL;
    float least = FLT_MAX;
    FILTER_EDICTS(unit, fetch_waits(unit, transport)) {
        float const gap = Vector2_distance(&unit->s.origin2, &transport->s.origin2);
        if (gap < least) best = unit, least = gap;
    }
    return best;
}

/* `unit` is told to go aboard `transport` and waits for it. False: this holder comes for nobody. */
bool S_CargoAwait(edict_t *unit, edict_t *transport) {
    edict_t *entry;
    if ((transport->aiflags & AI_IMMOBILE) || !S_UnitCanTranslate(transport) ||
        !S_CargoActorAbilityAlias(transport, BZ_ALOA)) return false;
    order_follow(unit, transport);
    if (unit->orders->follow_target != transport) return false;
    unit->orders->follow_gap = game.constants.followRange; /* one that is nearer stands */
    G_AddCargo(transport); /* what a new order of the transport is asked for (CAbilityStop) */
    if (!fetch_entry(transport) && (entry = S_SpellIdentityThinker(transport, BZ_ALOA, NULL))) entry->think = cargo_fetch_think;
    return true;
}

/* What the transport was on. 1.29.2's Zeppelin took its move and its patrol up again once the last unit was aboard; one
 * that held its position did not. */
static fetchOrder_t fetch_order_now(edict_t const *transport) {
    fetchOrder_t now = { .name = G_OrderId2String(G_GetCurrentOrderId(transport)) };
    if (now.name && (!strcmp(now.name, "load") || !strcmp(now.name, "holdposition"))) now.name = NULL;
    now.target = G_GetIssuedOrderTarget(transport);
    now.type = G_GetIssuedOrderPoint(transport, &now.point) ? UNIT_ORDER_TARGET_POINT :
        now.target ? UNIT_ORDER_TARGET_ENTITY : UNIT_ORDER_TARGET_NONE;
    return now;
}

/* The `load` emptied the queue: that order is first in it now, before those that waited there. */
static void fetch_queue_again(edict_t *transport, fetchOrder_t const *now, unitOrderQueue_t const *later) {
    unitOrderQueue_t *const queue = &transport->orders->queue;
    if (now->name) G_QueueUnitOrder(transport, now->name, now->type, &now->point, now->target, transport->s.player, 0.0f, 0);
    FOR_LOOP(i, MIN(later->count, MAX_UNIT_ORDER_QUEUE - queue->count))
        queue->entries[(queue->head + queue->count++) % MAX_UNIT_ORDER_QUEUE] =
            later->entries[(later->head + i) % MAX_UNIT_ORDER_QUEUE];
}

/* The transport's own `load` at the nearest unit that waits, its next think after the first was sent and right after each
 * one is aboard. False: nobody waits. */
bool S_CargoFetchNext(edict_t *transport) {
    edict_t *const entry = fetch_entry(transport), *const unit = entry ? fetch_nearest(transport) : NULL;
    if (!unit) {
        if (entry) G_FreeEdict(entry);
        return false;
    }
    if (S_CargoLoadNextWalks(transport, unit)) return true;
    fetchOrder_t const now = fetch_order_now(transport);
    unitOrderQueue_t const later = transport->orders->queue;
    entry->goalentity = unit;
    G_GetChannel(entry)->target_spawn_time = unit->spawn_time;
    fetching = true;
    bool const taken = G_IssueUnitTargetOrder(transport, "load", unit, false, transport->s.player);
    fetching = false;
    if (taken) fetch_queue_again(transport, &now, &later);
    else G_FreeEdict(entry); /* it takes no order now: they follow it */
    return taken;
}

/* A transport that takes or lets out units, or is on its way to let them out, does that first. */
void cargo_fetch_think(edict_t *entry) {
    edict_t *const transport = S_SpellChannelOwner(entry);
    umove_t const *const move = transport ? transport->currentmove : NULL;
    if (!transport || M_IsDead(transport)) G_FreeEdict(entry);
    else if (!transport->orders->cargo_unload_pending &&
             (!move || (move->proc != CAbilityCargoLoad && move->proc != CAbilityCargoDrop))) S_CargoFetchNext(transport);
}

/* Whether the transport's own `load` has lost its unit: it was given another order, or was paused. */
bool S_CargoFetchLost(edict_t *transport, edict_t *unit) {
    edict_t *const entry = fetch_entry(transport);
    if (!entry || S_SpellChannelTarget(entry) != unit || fetch_waits(unit, transport)) return false;
    entry->goalentity = NULL;
    return true;
}

/* The transport took an order, or was paused (`order` NULL): 1.29.2 ended the orders of all that waited at once, with no
 * event, and they stood. A player's `load` is finished first and sends nobody away. */
void S_CargoFetchOrdered(edict_t *transport, cstring_t order) {
    edict_t *const entry = fetching ? NULL : fetch_entry(transport);
    if (!entry) return;
    if (order && !strcmp(order, "load")) {
        entry->goalentity = NULL;
        return;
    }
    FILTER_EDICTS(unit, fetch_follows(unit, transport)) order_stop(unit);
    G_FreeEdict(entry);
}
