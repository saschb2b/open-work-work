/* A transport's Load order (Aloa): the transport goes to the unit and takes it (#1687). The hold itself, boarding and
 * unloading are in s_cargo.c, a unit that waits to be fetched in s_cargo_fetch.c. */
#include "s_cargo_load.h"
#include "s_cargo_query.h"

#define BZ_ALOA MAKEFOURCC('A','l','o','a')

static umove_t cargo_load_move_walk, cargo_load_move_moor;

/* 1.29.2 took the Footman 152 to 156 between centres (zeppelin-load.j): Load's own 80, not the hold's 160, beyond
 * both collisions (Zeppelin 48, Footman 31). */
static float cargo_load_reach(edict_t *transport, edict_t *target) {
    uint32_t const alias = S_CargoActorAbilityAlias(transport, BZ_ALOA);
    float const range = alias ? MAX(0.0f, G_AbilityLevel(alias, 1)->range) : 0.0f;
    return range + transport->collision + target->collision;
}

static bool cargo_load_flies(edict_t const *transport) { return (transport->aiflags & AI_FLYING) != 0; }

void S_CargoOrderEnd(edict_t *transport) {
    transport->goalentity = NULL;
    transport->orders->resource_goal = NULL;
    unit_stand(transport);
}

static void cargo_load_done(edict_t *transport) {
    if (S_WorkCastFinish(transport) && !S_CargoFetchNext(transport)) S_CargoOrderEnd(transport);
}

/* The unit is aboard and the order ends on the next think: 1.29.2's SPELL_FINISH came 0.02 s after the load. */
static umove_t cargo_load_move_done = { "stand", cargo_load_done, NULL, CAbilityCargoLoad };

/* Fix (#3201): the transport is at the unit. Load raises its spell events there, naming the unit and its place, and
 * takes it after them, so a "stop" in the EFFECT trigger leaves it out (cargo-spell-events.j). Ours raised none. The
 * unit a Zeppelin takes gets a stop and, with Defend, an undefend event, as 1.29.2's Footman did. A ship's unit came
 * aboard on an order of its own and gets no stop (ship-fetch.j). */
static void cargo_load_take(edict_t *transport, edict_t *target) {
    unit_setmove(transport, &cargo_load_move_done);
    if (!S_WorkCastBegin(transport, S_CargoActorAbilityAlias(transport, BZ_ALOA), target, &target->s.origin2) ||
        !S_CargoBoardTargetValid(target, transport)) return;
    if (cargo_load_flies(transport)) S_CargoPublishStop(target);
    if (S_UnitAbilityForOrder(target, "undefend", true))
        G_PublishIssuedImmediateOrder(target, G_OrderId("undefend"), target->s.player, "undefend");
    S_CargoTryLoad(transport, target);
}

/* Whether the unit is still there to be taken; without it the order is over. 1.29.2's Zeppelin raised a stop of its own
 * when the unit it had set out for by itself was sent elsewhere or paused, and none when it died (zeppelin-fetch.j). */
static bool cargo_load_goes_on(edict_t *transport, edict_t *target) {
    bool const lost = target && (cargo_load_flies(transport) ? S_CargoFetchLost(transport, target) :
                                                               !S_CargoBoards(target, transport));
    if (!lost && S_CargoBoardTargetValid(target, transport)) return true;
    if (lost && !M_IsDead(target) && !S_CargoTransportForUnit(target)) S_CargoPublishStop(transport);
    S_CargoOrderEnd(transport);
    return false;
}

/* The water ends: the ship can come no nearer to its unit. */
static bool cargo_load_ashore(edict_t *transport) {
    return transport->movement && (transport->movement->flow_goal_reached || transport->movement->flow_unreachable ||
        move_is_blocked(transport, M_DistanceToGoal(transport), unit_movedistance(transport)));
}

/* The load order's walk: the unit stands where it is and the transport comes to it. */
static void ai_cargo_load_walk(edict_t *transport) {
    edict_t *target = transport->orders->resource_goal;

    if (!cargo_load_goes_on(transport, target)) return;
    transport->goalentity = target;
    if (!S_MoveToLoadRange(transport, cargo_load_reach(transport, target)) &&
        (cargo_load_flies(transport) || !cargo_load_ashore(transport))) return;
    if (!cargo_load_flies(transport)) {
        unit_setmove(transport, &cargo_load_move_moor);
        return;
    }
    cargo_load_take(transport, target);
    if (transport->currentmove == &cargo_load_move_done) cargo_load_done(transport); /* a frame is longer than 0.02 s */
}

static umove_t cargo_load_move_walk = { "walk", ai_cargo_load_walk, NULL, CAbilityCargoLoad, .travel = true };

/* The ship lies at the shore until the unit it called has come aboard (S_CargoLoadTakes). */
static void ai_cargo_load_moor(edict_t *transport) { cargo_load_goes_on(transport, transport->orders->resource_goal); }

static umove_t cargo_load_move_moor = { "stand", ai_cargo_load_moor, NULL, CAbilityCargoLoad };

/* Fix (#3002): a ship cannot come to a unit on land, and ours took it across the shore. 1.29.2's ship gives the unit a
 * `board` order, with its event, right after its own `load`. The unit stands until the ship lies as near as the water
 * lets it, and walks the rest (ship-fetch.j). */
static void cargo_load_call(edict_t *transport) {
    edict_t *target = transport->orders->resource_goal;
    if (!S_CargoBoardTargetValid(target, transport)) {
        S_CargoOrderEnd(transport);
        return;
    }
    S_CargoBoardCalled(target, transport);
    unit_setmove(transport, &cargo_load_move_walk);
}

static umove_t cargo_load_move_call = { "stand", cargo_load_call, NULL, CAbilityCargoLoad };

/* A script's load order on a unit (IssueTargetOrder(zeppelin, "load", unit)): 1.29.2 answered true for an own unit
 * at any distance and false for an enemy, with no event. A transport that cannot move takes only a unit in reach, as
 * its button does. TODO: 1.29.2's Burrow refuses it (cargo-spell-events.j), and a mine's spell events are not measured. */
bool S_CargoOrderLoad(edict_t *transport, edict_t *target) {
    if (!S_CargoBoardTargetValid(target, transport)) return false;
    if ((transport->aiflags & AI_IMMOBILE) || !S_UnitCanTranslate(transport)) return S_CargoTryLoadOrdered(transport, target);
    transport->orders->resource_goal = target;
    transport->goalentity = target;
    move_reset_progress(transport);
    unit_setmove(transport, cargo_load_flies(transport) ? &cargo_load_move_walk : &cargo_load_move_call);
    return true;
}

/* A unit in reach is taken inside the order call, as in 1.29.2; it waited for the transport's next think. */
bool S_CargoLoadStartNow(edict_t *transport) {
    edict_t *target = transport->currentmove == &cargo_load_move_walk ? transport->orders->resource_goal : NULL;
    if (transport->currentmove == &cargo_load_move_call) {
        cargo_load_call(transport);
        return true;
    }
    if (!target) return false;
    if (Vector2_distance(&transport->s.origin2, &target->s.origin2) <= cargo_load_reach(transport, target))
        cargo_load_take(transport, target);
    return true;
}

/* A ship on its way to the unit it called: the unit stands. */
bool S_CargoIsComing(edict_t const *transport, edict_t const *unit) {
    return transport->currentmove == &cargo_load_move_walk && transport->orders->resource_goal == unit;
}

/* The unit a ship lies at the shore for is in reach. False: the ship waits for nobody, or for another one. */
bool S_CargoLoadTakes(edict_t *transport, edict_t *unit) {
    if (transport->currentmove != &cargo_load_move_moor || transport->orders->resource_goal != unit) return false;
    cargo_load_take(transport, unit);
    return true;
}

/* The next unit walks aboard a ship that lies at the shore: 1.29.2 raised no order for either of them then. */
bool S_CargoLoadNextWalks(edict_t *transport, edict_t *unit) {
    if (cargo_load_flies(transport) || transport->currentmove != &cargo_load_move_done ||
        !S_CargoWalkAboard(unit, transport)) return false;
    transport->goalentity = transport->orders->resource_goal = unit;
    unit_setmove(transport, &cargo_load_move_moor);
    return true;
}

bool S_CargoLoadMoveLeave(edict_t *transport, abilityCall_t const *call) {
    if (!transport || !transport->currentmove || transport->currentmove->proc != CAbilityCargoLoad ||
        (call && call->next_move_proc == CAbilityCargoLoad)) return false;
    S_WorkCastCut(transport);
    transport->orders->resource_goal = NULL;
    return true;
}
