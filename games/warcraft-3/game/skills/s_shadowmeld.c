#include "s_skills.h"

#define ID_ASHM MAKEFOURCC('A', 's', 'h', 'm')
#define ID_AHID MAKEFOURCC('A', 'h', 'i', 'd')
/* Presentation approximation: friendly/shared-vision viewers retain a ghosted
 * model at 35% opacity. Retail's exact final alpha and interpolation curve have
 * not been recovered; keep these presentation constants isolated from gameplay. */
#define WC3_SHADOWMELD_FRIENDLY_ALPHA 0.35f

static uint32_t shadowmeld_fade_ms(edict_t const *unit);
static bool shadowmeld_eligible(edict_t const *unit);

static bool shadowmeld_has_carried_ability(edict_t const *unit, uint32_t code) {
    /* No inventory holds no item (G_InventoryItem): answer before G_InventoryCanUseItems parses the unit's abilities,
     * which every creep an aura looked at paid at night (#1268). */
    if (!unit || !unit->inventory || !G_InventoryCanUseItems((edict_t *)unit)) return false;
    FOR_LOOP(slot, G_InventoryCapacity(unit)) {
        edict_t *item = G_InventoryItem((edict_t *)unit, slot);
        cstring_t abilities = item ? G_ItemAbilityList(item) : NULL;
        if (!abilities) continue;
        PARSE_LIST(abilities, name, parse_segment) {
            uint32_t const alias = strlen(name) == 4 ? FS_SLKKey(name) : 0;
            if (alias == code || (alias && G_AbilityCode(alias) == code)) return true;
        }
    }
    return false;
}

static bool shadowmeld_has_standard(edict_t const *unit) {
    return unit && (G_UnitAbilityLevel(unit, ID_ASHM) != 0 ||
                    shadowmeld_has_carried_ability(unit, ID_ASHM));
}

static bool shadowmeld_has_akama(edict_t const *unit) {
    return unit && G_UnitAbilityLevel(unit, ID_AHID) != 0;
}

static bool shadowmeld_has_ability(edict_t const *unit) {
    return shadowmeld_has_standard(unit) || shadowmeld_has_akama(unit);
}

static bool shadowmeld_ability_available(edict_t const *unit, bool akama) {
    uint32_t code = akama ? ID_AHID : ID_ASHM;
    return unit && (G_UnitAbilityLevel(unit, code) != 0 ? G_IsUnitAbilityAvailable(unit, code) :
                    (!akama && shadowmeld_has_carried_ability(unit, code)));
}

static bool shadowmeld_any_ability_available(edict_t const *unit) {
    return shadowmeld_ability_available(unit, false) || shadowmeld_ability_available(unit, true);
}

/* Retail Shadow Meld is conditional invisibility rather than an RF_HIDDEN
 * lifecycle. Keeping the source as explicit unit state lets the existing
 * player-relative invisibility query decide owner/detector visibility without
 * colliding with RF_HIDDEN uses such as cargo, mines, training, or revival. */
bool S_ShadowMeldActive(edict_t const *unit) {
    shadowMeld_t const *meld = G_GetShadowMeld(unit);
    /* A unit its first update has not reached yet is melded if that update will meld it at once (#1688): 1.29.2
     * read an Archer made at night invisible right after CreateUnit, before any frame ran. */
    if (!meld) return unit && unit->inuse && shadowmeld_eligible(unit) && shadowmeld_fade_ms(unit);
    return unit->inuse && meld->active && shadowmeld_any_ability_available(unit);
}

/* Presentation-only opacity for a viewer that is allowed to perceive the unit.
 * Smoothstep gives a gentle ease-in/ease-out fade instead of a visibly linear
 * alpha ramp. Gameplay still switches invisibility only when the 1.5s fade
 * completes; hostile/detector visibility remains owned by the shared query. */
float S_ShadowMeldPresentationAlpha(edict_t const *unit) {
    float t, eased;
    uint32_t elapsed, fade_ms;
    shadowMeld_t const *meld = G_GetShadowMeld(unit);

    if (!meld || !unit->inuse || !shadowmeld_any_ability_available(unit)) return 1.0f;
    if (meld->active) return WC3_SHADOWMELD_FRIENDLY_ALPHA;
    if (!meld->fading) return 1.0f;

    fade_ms = shadowmeld_fade_ms(unit);
    if (!fade_ms) return 1.0f;
    elapsed = G_Time() - meld->fade_start;
    t = MIN(1.0f, MAX(0.0f, (float)elapsed / (float)fade_ms));
    eased = t * t * (3.0f - 2.0f * t);
    return 1.0f - (1.0f - WC3_SHADOWMELD_FRIENDLY_ALPHA) * eased;
}

static void shadowmeld_set_hide_order(edict_t *unit, bool active) {
    gameClient_t *client;
    shadowMeld_t *meld = G_GetShadowMeld(unit);

    assert(unit && meld);
    if (meld->hide_order_active == active) return;
    meld->hide_order_active = active;
    client = G_GetPlayerClientByNumber(unit->s.player);
    if (client) G_InvalidateCommands(client);
}

void S_ShadowMeldBreak(edict_t *unit) {
    shadowMeld_t *meld = G_GetShadowMeld(unit);
    if (!meld) return;
    meld->fade_start = 0;
    meld->fading = false;
    meld->active = false;
    shadowmeld_set_hide_order(unit, false);
}

static uint32_t shadowmeld_fade_ms(edict_t const *unit) {
    static uint32_t bad_code, bad_level;
    uint32_t code = shadowmeld_has_standard(unit) ? ID_ASHM :
                    shadowmeld_has_akama(unit) ? ID_AHID : 0;
    uint32_t level = code ? G_UnitAbilityLevel(unit, code) : 0;
    if (!level && code == ID_ASHM && shadowmeld_has_carried_ability(unit, code)) level = 1;
    float duration = code && level ? S_SpellData(code, level, 1) : 0.0f; /* Shm1 / DataA */

    if (!(duration > 0.0f) || !isfinite(duration)) {
        if (code && (bad_code != code || bad_level != level)) {
            fprintf(stderr, "WC3 Shadow Meld: invalid Shm1 duration for %08x level %u\n",
                    (unsigned)code, (unsigned)level);
            bad_code = code; bad_level = level;
        }
        return 0;
    }
    return (uint32_t)(duration * 1000.0f + 0.5f);
}

static bool shadowmeld_stationary(edict_t const *unit) {
    if (!unit || M_IsDead((edict_t *)unit) || G_UnitHasFlag(unit, UNIT_FLAG_TRAINING) || G_GetConstruction(unit) ||
        (unit->svflags & SVF_NOCLIENT) || S_GoldMineWorkerIsInside((edict_t *)unit))
        return false;
    /* Ordinary idle and Hold Position stand moves do not own an ability proc.
     * Movement, Attack, Patrol, Harvest, Repair and other active behaviors do. */
    return !unit->currentmove || !unit->currentmove->proc;
}

static bool shadowmeld_eligible(edict_t const *unit) {
    if (!G_IsNight() || !shadowmeld_stationary(unit)) return false;
    return shadowmeld_any_ability_available(unit);
}

static void shadowmeld_update(edict_t *unit) {
    uint32_t now, fade_ms;
    bool eligible, first;
    shadowMeld_t *meld;

    if (!unit || !unit->inuse) return;
    if (!G_GetShadowMeld(unit) && !shadowmeld_has_ability(unit)) return;
    first = !G_GetShadowMeld(unit);
    meld = G_AddShadowMeld(unit);
    if (!shadowmeld_any_ability_available(unit)) {
        S_ShadowMeldBreak(unit);
        return;
    }
    fade_ms = shadowmeld_fade_ms(unit);
    eligible = fade_ms && shadowmeld_eligible(unit);
    if (!eligible) {
        meld->fade_start = 0;
        meld->fading = false;
        meld->active = false;
        return;
    }
    if (meld->active) return;
    /* Fix (#1688): a unit that is eligible from its first update (made standing at night) hides at once. 1.29.2's
     * Archers made at night read invisible right after CreateUnit, at map start and at 4.0 s; the engine faded them
     * in over Shm1 (1.5 s). One standing at nightfall, or stopping after a walk, still fades (probe unit-shadowmeld.j). */
    if (first) {
        meld->fading = false, meld->active = true;
        return;
    }

    now = G_Time();
    if (!meld->fading) {
        meld->fade_start = now;
        meld->fading = true;
        return;
    }
    if ((uint32_t)(now - meld->fade_start) >= fade_ms) {
        meld->fading = false;
        meld->active = true;
    }
}

/* Both stock Shadow Meld (Ashm) and Shadow Meld (Akama) (Ahid) own the
 * passive/update state and expose Warcraft's no-target "ambush" Hide order.
 * They stay separate handlers because retail ability metadata treats them as
 * distinct effect classes.  The Akama variant additionally disables automatic
 * enemy acquisition even when the player has not explicitly issued Hide. */
static intptr_t shadowmeld_common(edict_t *ent, abilityMsg_t msg, abilityCall_t const *call, bool akama) {
    shadowMeld_t *meld = G_GetShadowMeld(ent);
    switch (msg) {
    case A_UPDATE:
        if (meld || shadowmeld_ability_available(ent, akama)) shadowmeld_update(ent);
        return ent && shadowmeld_has_ability(ent);
    case A_NO_ACQUIRE:
        return ent && shadowmeld_ability_available(ent, akama) &&
               ((meld && meld->hide_order_active) || (akama && shadowmeld_has_akama(ent)));
    case A_NO_RETALIATE:
    case A_TOGGLE_ON:
        return ent && shadowmeld_ability_available(ent, akama) && meld && meld->hide_order_active;
    case A_MOVE_LEAVE:
        /* Fix (#1688): a stand or hold move (no procedure) replacing the stand keeps the unit melded, as stop and hold
         * position did in 1.29.2; only a behaviour with a procedure (walk, attack, cast) or an unknown one breaks it. */
        if (call && !call->next_move_proc) return false;
        if (meld && (meld->active || meld->fading || meld->hide_order_active)) {
            S_ShadowMeldBreak(ent);
            return true;
        }
        return false;
    case A_ORDER_ACCEPTED:
        /* Fix (#1688): stop and hold position leave the unit where it is, so 1.29.2 kept a hidden Archer hidden
         * through them and through Hide (probe unit-shadowmeld.j, D, E and F); the engine broke it and faded it in
         * again. They still end an explicit Hide. Any other order shows the unit. */
        if (!ent || !call || !call->order || !strcmp(call->order, "ambush")) return false;
        if (!strcmp(call->order, "stop") || !strcmp(call->order, "holdposition")) {
            if (meld) shadowmeld_set_hide_order(ent, false);
        } else S_ShadowMeldBreak(ent);
        return false;
    case A_DISABLE:
    case A_DEATH:
    case A_UNIT_REMOVE:
        S_ShadowMeldBreak(ent);
        return true;
    case A_UNIT_INIT:
        if (ent && !shadowmeld_has_ability(ent)) S_ShadowMeldBreak(ent);
        return false;
    case A_VALIDATE:
        return ent && G_IsNight() && shadowmeld_ability_available(ent, akama);
    case A_EXECUTE:
        if (!ent || !G_IsNight() || !shadowmeld_ability_available(ent, akama)) return false;
        order_stop_cleanup(ent);
        meld = G_AddShadowMeld(ent);
        shadowmeld_set_hide_order(ent, true);
        if (!meld->active) {
            meld->fade_start = 0;
            meld->fading = false;
        }
        return true;
    default:
        return CAbilitySimpleSpell(ent, msg, call);
    }
}

BZ_ABILITY_PROC(CAbilityShadowMeld) {
    return shadowmeld_common(ent, msg, call, false);
}

/* Ahid is the distinct Shadow Meld (Akama) effect class.  Keep its permanent
 * no-auto-acquire policy local to that class; do not collapse it into Ashm.
 * The current classic data baseline remains night-only. */
BZ_ABILITY_PROC(CAbilityShadowMeldAkama) {
    return shadowmeld_common(ent, msg, call, true);
}
