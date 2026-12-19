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

/* Whether the order casts one of the unit's spells that takes a point. */
static bool order_takes_point(edict_t *unit, uint32_t order) {
    cstring_t const name = G_OrderId2String(order);
    uint32_t const code = name ? G_UnitSpellForOrder(unit, name) : S_UnitAbilityForOrderId(unit, order);
    ability_t const *spell = code ? S_SpellAbilityForCode(code) : NULL;
    spellTargetType_t const type = spell ? S_SpellTargetTypeForCode(spell, code) : SPELL_TARGET_NONE;
    return type == SPELL_TARGET_POINT || type == SPELL_TARGET_UNIT_OR_POINT;
}

/* Fix (#3065): a script's target order on a point spell ("flamestrike" at a Footman) was refused, as is one on a spell
 * that takes units or points at a widget outside its list. 1.29.2 issues the point order at the widget's place, which
 * the cast keeps while the unit walks off, dies or is removed, at any unit, item, tree or building
 * (tools/parity/probes/point-order-unit.j, spell-order-forms.j; script-spell-aims.md). */
bool G_ScriptTargetOrder(edict_t *unit, uint32_t order, edict_t *target) {
    script_order_depth++;
    bool accepted = G_IssueTargetOrderById(unit, order, target);
    if (!accepted && unit && target && target->inuse && order_takes_point(unit, order))
        accepted = G_IssuePointOrderById(unit, order, &target->s.origin2);
    script_order_depth--;
    return accepted;
}

bool G_ScriptGroupPointOrder(edict_t *const *units, uint32_t count, uint32_t order, vec2_t const *point) {
    script_order_depth++;
    bool const accepted = S_MoveScriptGroupOrder(units, count, order, point);
    script_order_depth--;
    return accepted;
}
