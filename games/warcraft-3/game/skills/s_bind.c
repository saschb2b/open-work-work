/*
 * s_bind.c -- what a unit that is held where it is still does (#2139).
 *
 * 1.29.2 (tools/parity/probes/hold-keeps-order.j, net-on-errands.j and net-on-workers.j, a player's units):
 * - Under a net and in the pause Purge begins with, a unit keeps its order. It turns towards its way, stands, and walks
 *   on when it is free. It fights what it reaches, and takes a new order at once.
 * - A net ends the work a unit does at a place for good: chopping with its order's event again, a channel with `stop`,
 *   repairing and building without one. The ways there and home go on afterwards. Purge ends nothing.
 * - Entangling Roots end every order there was, and take a new one as a net does.
 * - Cyclone, Sleep, Aerial Shackles and Storm Bolt stun: units/held_orders.c.
 * Ours ended the walk under Purge, refused every walk order under the three, and a net took the goal away under
 * whatever the unit did: an attack-mover marched on the spot, and a Peasant between two chops read the goal of nobody.
 */
#include "s_skills.h"
#include "units/leave_orders.h"

bool S_UnitIsEntanglingRooted(edict_t const *unit) {
    return unit && G_UnitStatusLevel(unit, MAKEFOURCC('B', 'E', 'e', 'r')); /* Distinct from generic ROOTED: Roots also disarms. */
}

bool S_UnitIsDisarmed(edict_t const *unit) {
    return S_UnitIsEntanglingRooted(unit) ||
           (unit && G_UnitStatusLevel(unit, MAKEFOURCC('B', 'm', 'l', 't')));
}

/* Held where it is, and awake: a net, Entangling Roots, the pause of a Purge. */
bool S_UnitIsBound(edict_t const *unit) {
    return unit_hasstatusstate(unit, WC3_STATUS_STATE_ROOTED) || S_PurgeIsImmobilized(unit);
}

/* Takes an order that walks, at once or, bound, when it is free. */
bool S_UnitTakesWalk(edict_t const *unit) {
    return unit && !S_ManaFlareActive(unit) && !G_UnitStandsFast(unit) && !S_UnitIsCycloned(unit) &&
        !unit_hasstatusstate(unit, WC3_STATUS_STATE_STUNNED);
}

/* Move owns translation eligibility. False means the unit cannot change position this tick. Entangling Roots is also a
 * disarm; attack owns that separate check. */
bool S_UnitCanTranslate(edict_t const *unit) { return S_UnitTakesWalk(unit) && !S_UnitIsBound(unit); }

/* Whether the unit works at a place, a walk there or back and the wait at a mine aside, with the event that ends this
 * work. A miner at work is inside its mine, out of a spell's reach. */
static bool bind_ends_work(edict_t *unit) {
    umove_t const *const move = unit->currentmove;
    abilityProc_t const proc = move && !move->travel ? move->proc : NULL;
    edict_t *const target = G_GetIssuedOrderTarget(unit);
    if (S_SpellIsChanneling(unit)) {
        G_PublishIssuedImmediateOrder(unit, G_OrderId("stop"), unit->s.player, "stop");
        return true;
    }
    /* TODO: a builder that roots catch gets `stop` and `repair` first (net-on-workers.j). */
    if (proc == CAbilityRepair || proc == CAbilityRepairGeneric) return true;
    if (proc != CAbilityHarvest && proc != CAbilityWispHarvest && proc != CAbilityAcolyteHarvest) return false;
    if (target) G_PublishIssuedTargetOrder(unit, G_GetIssuedOrderId(unit), target, unit->s.player, NULL);
    return true;
}

/* A net ends the work and leaves every other order. */
void S_NetEndsWork(edict_t *unit) {
    if (!S_GoldMineWorkerIsInside(unit) && bind_ends_work(unit)) order_stop(unit);
}

/* Entangling Roots leave no order; a Defend or Immolation of the unit issues its off order, as in a pause. */
void S_RootsEndOrder(edict_t *unit) {
    if (S_GoldMineWorkerIsInside(unit)) return;
    G_PublishLeaveOrders(unit);
    bind_ends_work(unit);
    order_stop(unit);
}

/* A stun or a pause ends the swing, the chop or the hammering a unit is at, and it stands. The work starts over once the
 * unit is free: 1.29.2 issues its order again (hold-keeps-order.j, input-held-poses.j). Fix (#2139): it froze in its pose
 * and went on with what was left of the swing. The approach of each work starts it, or goes after a target that left. */
void S_WorkStartsOver(edict_t *unit) {
    umove_t const *const move = unit->currentmove;
    if (!move || move->travel) return;
    if (move->proc == CAbilityAttack || move->proc == CAbilityAttackGround) S_AttackStartsOver(unit);
    else if (move->proc == CAbilityHarvest) harvest_walk(unit);
    else if (move->proc == CAbilityRepair || move->proc == CAbilityRepairGeneric) S_RepairStartsOver(unit);
}
