#include "skills/s_timed_aura.h"
#include "skills/s_skills.h"

#define TIMED_AURA_CONTACT_MS 500
#define TIMED_AURA_LIFETIME_MS 4000

static uint32_t timed_auras_updated = UINT32_MAX;

static bool timed_aura_janggo_held(edict_t const *unit) {
    FOR_LOOP(i, unit->inventory ? MAX_INVENTORY : 0) {
        cstring_t const abilities = G_ItemAbilityList(G_InventoryItem(unit, i));
        if (!abilities) continue;
        PARSE_LIST(abilities, token, parse_segment) {
            if (strlen(token) == 4 && FS_SLKKey(token) == TIMED_JANGGO_ABILITY &&
                i < G_InventoryCapacity(unit) && G_InventoryCanUseItems(unit)) return true;
        }
    }
    return false;
}

void S_TimedAuraOwnershipChanged(edict_t *unit) {
    bool const active[TIMED_AURA_COUNT] = {
        G_UnitAbilityLevel(unit, TIMED_DEVOTION_ABILITY) > 0,
        G_UnitAbilityLevel(unit, TIMED_JANGGO_ABILITY) > 0 || timed_aura_janggo_held(unit),
    };
    timedAuraProvider_t *provider = G_GetTimedAuraProvider(unit);
    if (!active[TIMED_AURA_DEVOTION] && !active[TIMED_AURA_JANGGO]) {
        if (provider) G_FreeTimedAuraProvider(unit);
        return;
    }
    if (!provider) provider = G_AddTimedAuraProvider(unit);
    FOR_LOOP(i, TIMED_AURA_COUNT) {
        if (!active[i]) {
            provider->first_check[i] = 0;
        } else if (!provider->first_check[i]) {
            /* Like the regeneration check grid, observe the completed simulation frame at the boundary. */
            provider->first_check[i] = G_Time() + TIMED_AURA_CONTACT_MS + FRAMETIME;
            memset(provider->contacts[i], 0, sizeof(provider->contacts[i]));
        }
    }
}

bool S_TimedAuraSourceOwns(edict_t const *unit, uint32_t alias) {
    if (alias != TIMED_DEVOTION_ABILITY && alias != TIMED_JANGGO_ABILITY) return false;
    timedAuraProvider_t const *provider = G_GetTimedAuraProvider(unit);
    return provider && provider->first_check[alias == TIMED_DEVOTION_ABILITY ? TIMED_AURA_DEVOTION : TIMED_AURA_JANGGO];
}

static bool timed_aura_source_active(edict_t const *unit, timedAuraFamily_t family) {
    return family == TIMED_AURA_DEVOTION ? S_DevotionAuraSourceActive(unit) : S_AuraUnitActive(unit);
}

static void timed_aura_apply(timedAuraSource_t const *source, edict_t *recipient, abilityLevel_t const *row) {
    timedAuraRecipient_t *state = G_AddTimedAuraRecipient(recipient);
    timedAuraEffect_t *effect = &state->effect[source->family];
    float primary = row->data[0].number + G_UnitUpgradeAbilityBonus(source->unit, ID_UPGRADE_EFFECT_AURA_DATA, source->alias);
    if (source->family == TIMED_AURA_DEVOTION && row->data[1].number != 0.0f)
        primary *= recipient->data.UnitBalance->baseArmor;
    if (effect->expires > G_Time() && effect->value[0] > primary && effect->serial != source->unit->serial)
        return;
    *effect = MAKE(timedAuraEffect_t,
        .expires = G_Time() + TIMED_AURA_LIFETIME_MS,
        .source = source->unit->s.number, .serial = source->unit->serial,
        .alias = source->alias, .rank = source->rank,
        .value = { primary, row->data[1].number });
}

/* A check grants to new contacts on the 0.5 s grid. Every fourth check also renews established contacts. */
static void timed_aura_check(timedAuraSource_t const *source, timedAuraProvider_t *provider, bool periodic) {
    uint32_t contacts[sizeof(provider->contacts[0]) / sizeof(provider->contacts[0][0])] = {0};
    if (timed_aura_source_active(source->unit, source->family)) {
        abilityLevel_t const *row = G_AbilityLevel(source->alias, source->rank);
        FILTER_EDICTS(unit, unit->inuse && unit->data.UnitBalance && S_AuraUnitActive(unit)) {
            if (!S_FriendlyAuraReaches(source->unit, unit, row)) continue;
            uint32_t const word = unit->s.number / 32u;
            uint32_t const bit = 1u << (unit->s.number % 32u);
            contacts[word] |= bit;
            if (periodic || !(provider->contacts[source->family][word] & bit) ||
                G_Time() - unit->spawn_time < TIMED_AURA_CONTACT_MS)
                timed_aura_apply(source, unit, row);
        }
    }
    memcpy(provider->contacts[source->family], contacts, sizeof(contacts));
}

void S_UpdateTimedAuras(void) {
    uint32_t const now = G_Time();
    if (timed_auras_updated == now) return;
    timed_auras_updated = now;
    uint32_t count;
    timedAuraSource_t const *sources = S_TimedAuraSources(&count);
    FOR_LOOP(i, count) {
        timedAuraSource_t const *source = sources + i;
        timedAuraProvider_t *provider = G_GetTimedAuraProvider(source->unit);
        if (!provider || !source->unit->inuse) continue;
        uint32_t const first = provider->first_check[source->family];
        if (!first || now < first) continue;
        uint32_t const age = now - first + TIMED_AURA_CONTACT_MS;
        if (age % TIMED_AURA_CONTACT_MS < FRAMETIME)
            timed_aura_check(source, provider, age % AURA_UPDATE_MS < FRAMETIME);
    }
}

void S_ResetTimedAuras(void) {
    timed_auras_updated = UINT32_MAX;
}

timedAuraEffect_t const *S_TimedAuraEffect(edict_t *unit, timedAuraFamily_t family) {
    if (!unit || !unit->inuse) return NULL;
    S_UpdateTimedAuras();
    timedAuraRecipient_t *state = G_GetTimedAuraRecipient(unit);
    if (!state) return NULL;
    if (!S_AuraUnitActive(unit)) {
        G_FreeTimedAuraRecipient(unit);
        return NULL;
    }
    timedAuraEffect_t *effect = &state->effect[family];
    if (effect->expires > G_Time()) {
        edict_t const *source = effect->source < globals.num_edicts ? g_edicts + effect->source : NULL;
        bool const lost = !source || !source->inuse || source->serial != effect->serial ||
                          M_IsDead(source) || G_IsDeferredFree(source);
        if (lost ? family == TIMED_AURA_DEVOTION : timed_aura_source_active(source, family))
            return effect;
        effect->expires = 0;
    }
    if (state->effect[TIMED_AURA_DEVOTION].expires <= G_Time() && state->effect[TIMED_AURA_JANGGO].expires <= G_Time())
        G_FreeTimedAuraRecipient(unit);
    return NULL;
}

void S_RemoveTimedDevotionAura(edict_t *unit) {
    if (!S_TimedAuraEffect(unit, TIMED_AURA_DEVOTION)) return;
    /* Keep the provider's established contact so the next refresh reapplies the effect. */
    G_GetTimedAuraRecipient(unit)->effect[TIMED_AURA_DEVOTION].expires = 0;
    S_UpdateHeroAuraEffects(unit);
    G_InvalidateUnitInfoPanel(unit);
}
