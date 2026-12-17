/* Cargo abilities that let every occupant out at once: Drop Instant (Adri) and the Burrow's Stand Down (Astd). They
 * use only the cargo API in s_skills.h; the hold itself, loading and timed unloading are in s_cargo.c. */
#include "s_skills.h"
#include "hud/command_card_refresh.h"

/* ---- Drop Instant (Adri): unload every occupant immediately ------------- */
BZ_COMMAND_PROC(AbilityCargoDropInstant) {
    edict_t *caster = G_GetMainSelectedUnit(clent->client);
    cargo_t *hold = G_GetCargo(caster);
    if (!caster || !hold || hold->count == 0) return;
    /* Retire timed unloading before a new passenger can board this frame. */
    order_stop_cleanup(caster);
    cargo_drop_all(caster);
    G_RefreshCommandCardPreservingMode(clent);
}

/* ---- Stand Down (Astd): stop combat, then unload all Burrow occupants --- */
void S_CargoStandDown(edict_t *caster) {
    if (!caster || !S_CargoIsBurrow(caster)) return;

    /* Stand Down is also the authoritative exit from the occupied Burrow
     * combat state.  Disable the live attack/order before cargo removal so an
     * in-progress repeating attack cannot keep driving after the Peons leave.
     * Reuse normal Stop semantics so attack-move/patrol/follow state and queued
     * orders are retired consistently with the command-card Stop button. */
    order_stop_cleanup(caster);
    caster->goalentity = NULL;
    /* 1.29.2 fired two stop orders for each Peon that Stand Down let out (burrow-stations.j). */
    cargo_t const *hold = G_GetCargo(caster);
    FOR_LOOP(i, hold ? hold->count * 2 : 0) {
        edict_t *peon = S_CargoUnitAt(caster, i / 2);
        if (peon) G_PublishIssuedImmediateOrder(peon, G_OrderId("stop"), peon->s.player, "stop");
    }
    /* #2273. Each Peon claims the next free exit in admission order, like the Stop events above. */
    while (hold && hold->count) S_CargoUnloadAt(caster, 0);
}

/* Fix (#1764): Stand Down answered only the command card; 1.29.2 takes a script's standdown too (burrow-stations.j). */
BZ_ABILITY_PROC(CAbilityStandDown) {
    bool issued = false;

    if (msg == A_ORDER) return S_CargoIsBurrow(ent) && (S_CargoStandDown(ent), true);
    if (msg != A_COMMAND) return false;
    edict_t *clent = call && call->entity ? call->entity : ent;
    FOR_CONTROLLABLE_SELECTED_UNITS(clent->client, caster) {
        if (!S_CargoIsBurrow(caster)) continue;
        S_CargoStandDown(caster);
        issued = true;
    }
    if (issued) G_RefreshCommandCardPreservingMode(clent);
    return true;
}
