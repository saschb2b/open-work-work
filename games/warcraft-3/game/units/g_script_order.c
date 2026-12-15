#include "g_local.h"
#include "skills/s_skills.h"
#include "units/construction_finish.h"
#include "units/script_order.h"

/* A native's synchronous order dispatch can enter another script. Scope refusals to that dispatch and release the
 * scope before the native drains issued-order events. Deferred pickup keeps its provenance with the move. */
static unsigned script_order_depth;

bool G_ScriptOrderActive(void) { return script_order_depth != 0; }

bool G_ScriptImmediateOrder(edict_t *unit, uint32_t order) {
    script_order_depth++;
    bool const accepted = G_IssueImmediateOrderById(unit, order);
    script_order_depth--;
    return accepted;
}

bool G_ScriptPointOrder(edict_t *unit, uint32_t order, vec2_t const *point, bool *held_for_construction) {
    bool accepted;
    bool const move = order == G_OrderId("move");
    *held_for_construction = move && G_HoldConstructionMove(unit, point, &accepted);
    if (*held_for_construction) return accepted;
    if (move && unit && (unit->s.renderfx & RF_HIDDEN) &&
        S_CargoIsEntangledHarvester(unit, G_GetIssuedOrderTarget(unit))) return false;
    script_order_depth++;
    accepted = G_IssuePointOrderById(unit, order, point);
    script_order_depth--;
    return accepted;
}

bool G_ScriptTargetOrder(edict_t *unit, uint32_t order, edict_t *target) {
    script_order_depth++;
    bool const accepted = G_IssueTargetOrderById(unit, order, target);
    script_order_depth--;
    return accepted;
}

bool G_ScriptGroupPointOrder(edict_t *const *units, uint32_t count, uint32_t order, vec2_t const *point) {
    script_order_depth++;
    bool const accepted = S_MoveScriptGroupOrder(units, count, order, point);
    script_order_depth--;
    return accepted;
}
