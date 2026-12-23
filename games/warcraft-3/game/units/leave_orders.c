#include "g_local.h"
#include "skills/s_skills.h"
#include "units/hero_ability_delete.h"
#include "units/leave_orders.h"

/* The off orders 1.29.2 issues for a unit's toggles as the unit dies, is removed, decays, changes owner, is paused or
 * unpaused, is revived or loses the ability (tools/parity/probes/undefend-events.j, #3199): Defend's "undefend"
 * (852056) and Immolation's "unimmolation" (852178), whether the toggle is on or off. Mana Shield and a Priest's Heal
 * issued none. Unit indexing libraries give every unit a hidden Defend and free a unit's number on the "undefend" that
 * reads the ability's level 0; ours issued it only for a unit a transport took in (ai_cargo_load_walk), so such a
 * map never freed a removed unit's number. Not measured: Magic Defense and the other toggles. */
static cstring_t const leave_orders[LEAVE_TOGGLES] = { "undefend", "unimmolation" };

/* The unit's toggles with an off order of leave_orders, the first one answering each order (S_UnitAbilityForOrder). */
uint32_t G_LeaveToggles(edict_t *unit, leaveToggle_t *out) {
    uint32_t n = 0;
    FOR_LOOP(i, unit && unit->unit_state ? LEAVE_TOGGLES : 0) {
        uint32_t const code = S_UnitAbilityForOrder(unit, leave_orders[i], true);
        if (code) out[n++] = (leaveToggle_t){ .code = code, .order = leave_orders[i] };
    }
    return n;
}

/* The order events alone: the unit does not take the order, so its current order stays. A paused Footman under a move
 * read the move again after the unpause in 1.29.2 (#1454) although its Defend issued "undefend" in both calls. */
static void leave_publish(edict_t *unit, leaveToggle_t const *toggles, uint32_t n) {
    FOR_LOOP(i, n) {
        G_PublishEventWithValue(unit, EVENT_PLAYER_UNIT_ISSUED_ORDER, NULL, (int32_t)G_OrderId(toggles[i].order));
        G_PublishEventWithValue(unit, EVENT_UNIT_ISSUED_ORDER, NULL, (int32_t)G_OrderId(toggles[i].order));
    }
}

/* The off orders with the toggles in place: a script reads level 1 in them. 1.29.2 issued them right before the death
 * events, inside SetUnitOwner after the old owner's "stop", inside PauseUnit and ReviveHero. */
uint32_t G_PublishLeaveOrders(edict_t *unit) {
    leaveToggle_t toggles[LEAVE_TOGGLES];
    uint32_t const n = G_LeaveToggles(unit, toggles);
    leave_publish(unit, toggles, n);
    return n;
}

/* The unit's removal, by RemoveUnit or its corpse's decay: 1.29.2 took the toggles away first, so a script reads level
 * 0, and the unit's type, owner and user data still answer. A living unit RemoveUnit took had them a first time as its
 * life ended, reading level 1 (G_PublishRemovedUnitDeath). */
uint32_t G_RemoveLeaveToggles(edict_t *unit) {
    leaveToggle_t toggles[LEAVE_TOGGLES];
    uint32_t const n = G_LeaveToggles(unit, toggles);
    FOR_LOOP(i, n) G_DeleteHeroAbility(unit, toggles[i].code);
    leave_publish(unit, toggles, n);
    return n;
}

/* The toggles a change of the unit's type took (units/unit_form.c): 1.29.2 issues each one's off order twice, reading
 * level 0 and the new type, before the morph's FINISH. At the end of a building's upgrade it does so once, since it
 * issued the first as the upgrade began (tools/parity/probes/morph-abilities2.j, #3267). */
void G_PublishLostToggles(edict_t *unit, leaveToggle_t const *had, uint32_t n) {
    FOR_LOOP(i, n) {
        if (S_UnitAbilityForOrder(unit, had[i].order, true)) continue;
        FOR_LOOP(k, G_UnitIsStructure(unit) ? 1 : 2) leave_publish(unit, had + i, 1);
    }
}

/* A RemoveUnit unit's queued events are dropped (G_ExecuteEvent); these off orders outlive it, as its death events do,
 * since G_RunDeferredFrees issues them while the unit waits in that queue. */
bool G_LeaveOrderEvent(EVENTTYPE type, int32_t order_id) {
    if (type != EVENT_PLAYER_UNIT_ISSUED_ORDER && type != EVENT_UNIT_ISSUED_ORDER) return false;
    FOR_LOOP(i, LEAVE_TOGGLES) if ((int32_t)G_OrderId(leave_orders[i]) == order_id) return true;
    return false;
}

/* UnitRemoveAbility on one of them: 1.29.2 issued its off order twice inside the call, both reading level 0. */
uint32_t G_RemoveLeaveToggle(edict_t *unit, uint32_t code) {
    leaveToggle_t toggles[LEAVE_TOGGLES];
    uint32_t const n = G_LeaveToggles(unit, toggles);
    FOR_LOOP(i, n) {
        if (toggles[i].code != code) continue;
        if (!G_DeleteHeroAbility(unit, code)) return 0;
        leave_publish(unit, toggles + i, 1), leave_publish(unit, toggles + i, 1);
        return 1;
    }
    return 0;
}
