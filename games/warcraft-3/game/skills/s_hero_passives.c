#include "s_skills.h"
#include "skills/s_hero_aura.h"
#include "skills/s_timed_aura.h"
#include "units/ability_ranks.h"

#define ID_ITEM_INVIS MAKEFOURCC('A', 'I', 'v', 'i')
#define ID_CRITICAL_STRIKE MAKEFOURCC('A', 'O', 'c', 'r')
#define ID_CREEP_CRITICAL_STRIKE MAKEFOURCC('A', 'C', 'c', 't')
#define ID_SPIKED_CARAPACE MAKEFOURCC('A', 'U', 't', 's')
#define ID_SPIKED_BARRICADES MAKEFOURCC('A', 's', 'p', 'i')
#define ID_PULVERIZE MAKEFOURCC('A', 'w', 'a', 'r')
#define ID_EVASION MAKEFOURCC('A', 'E', 'e', 'v')
#define ID_MANA_SHIELD MAKEFOURCC('A', 'N', 'm', 's')
#define ID_DRUNKEN_BRAWLER MAKEFOURCC('A', 'N', 'd', 'b')
#define ID_DRUNKEN_BRAWLER_CAMPAIGN MAKEFOURCC('A','c','d','b')
#define ID_SEARING_ARROWS MAKEFOURCC('A', 'H', 'f', 'a')
#define ID_DESTROYER_ORB MAKEFOURCC('A', 'f', 'a', 'k')
#define ID_COLD_ARROWS MAKEFOURCC('A', 'H', 'c', 'a')
#define ID_FROST_ATTACK MAKEFOURCC('A', 'f', 'r', 'a')
#define ID_POISON_ARROWS MAKEFOURCC('A', 'E', 'p', 'a')

/* TFT Frost Attack (Afra) is implemented by the passive-ability class and
 * inherits APas as its base code. Preserve its alias identity for attack
 * damage and status application. */
static bool cold_attack_ability(uint32_t code) {
    uint32_t const base = G_AbilityCode(code);
    return code == ID_FROST_ATTACK || base == ID_FROST_ATTACK || base == ID_COLD_ARROWS;
}

typedef struct {
    uint32_t code, data;
    bool enemy;
} aura_cache_key_t;

enum { HERO_AURA_CACHE_KEYS = 14 };

static aura_cache_key_t const aura_cache_keys[HERO_AURA_CACHE_KEYS] = {
    { ID_BRILLIANCE, 1 },
    { ID_DEVOTION_AURA, 1 },
    { ID_UNHOLY_AURA, 1 },
    { ID_UNHOLY_AURA, 2 },
    { ID_ENDURANCE_AURA, 1 },
    { ID_ENDURANCE_AURA, 2 },
    { ID_VAMPIRIC_AURA, 1 },
    { ID_TRUESHOT_AURA, 1 },
    { ID_THORNS_AURA, 1 },
    { ID_COMMAND_AURA, 1 },
    { ID_COMMAND_AURA_NEUTRAL, 1 },
    { ID_WAR_DRUMS, 1 },
    { ID_SLOW_AURA, 1, true },
    { ID_SLOW_AURA, 2, true }
};

/* Each provider family's base rawcode, by auraOwnedSlot_t. `combat` below can reference the same owned ability more
 * than once for its separate data columns. */
static uint32_t const aura_owned_codes[AURA_OWNED_COUNT] = {
    ID_REGEN_LIFE_ORC, ID_REGEN_LIFE_BLIGHT, ID_REGEN_MANA,
    ID_DEVOTION_AURA, ID_UNHOLY_AURA, ID_BRILLIANCE,
    ID_ENDURANCE_AURA, ID_VAMPIRIC_AURA, ID_TRUESHOT_AURA,
    ID_THORNS_AURA, ID_COMMAND_AURA, ID_COMMAND_AURA_NEUTRAL,
    ID_WAR_DRUMS, ID_SLOW_AURA
};

/* Parallel to aura_cache_keys: an authored combat DataA/DataB entry always
 * refers to exactly one resolved owned aura family. Avoid searching the
 * 14-family table again for every combat key on every provider refresh. */
static uint8_t const aura_combat_owned_slots[HERO_AURA_CACHE_KEYS] = {
    AURA_OWNED_BRILLIANCE, AURA_OWNED_DEVOTION,
    AURA_OWNED_UNHOLY, AURA_OWNED_UNHOLY,
    AURA_OWNED_ENDURANCE, AURA_OWNED_ENDURANCE,
    AURA_OWNED_VAMPIRIC, AURA_OWNED_TRUESHOT,
    AURA_OWNED_THORNS, AURA_OWNED_COMMAND,
    AURA_OWNED_COMMAND_NEUTRAL, AURA_OWNED_WAR_DRUMS,
    AURA_OWNED_SLOW, AURA_OWNED_SLOW
};

/* Ability ownership is stable across most simulation frames. Keep the resolved
 * aura families per edict and invalidate at the narrow ownership mutation
 * points; the live provider/effect snapshot below is still rebuilt per frame. */
typedef struct {
    edict_t *unit;
    unitState_t *unit_state;
    UnitAbilities_t const *unit_abilities;
    cstring_t ability_list;
    uint32_t spawn_time;
    uint32_t class_id;
    uint32_t ability_generation;
    uint32_t ownership_generation;
    uint32_t global_generation;
    auraAbilityRef_t owned[AURA_OWNED_COUNT];
    bool valid;
} auraOwnedAbilityCacheEntry_t;

static auraOwnedAbilityCacheEntry_t aura_owned_ability_cache[MAX_ENTITIES];
static uint32_t aura_owned_ability_generation[MAX_ENTITIES];
static uint32_t aura_owned_ability_global_generation = 1;

typedef enum {
    REGEN_FAMILY_LIFE_ORC,
    REGEN_FAMILY_LIFE_BLIGHT,
    REGEN_FAMILY_MANA,
    REGEN_FAMILY_COUNT
} regenFamily_t;

typedef enum {
    REGEN_VALUE_NORMAL,
    REGEN_VALUE_MAXIMUM,
    REGEN_VALUE_COUNT
} regenValue_t;

static auraProvider_t regen_sources[MAX_ENTITIES];
static uint32_t regen_source_count;
static uint32_t regen_cache_frame = UINT_MAX;
static uint32_t regen_cache_generation = UINT_MAX;
static bool regen_scan_dirty; /* a unit's auras may have changed since this frame's last scan */
/* Rows of the effect bindings (s_aura_art.c) regen_aura_cache_update clears: rows at or past it are zero. */
static uint32_t regen_overlay_rows;
/* Visual-only, rebuilt on level/map reset and save restore. The per-entity
 * generation checks avoid retaining an effect across recycled edict slots. */
static edict_t *spiked_barricades_fx[MAX_ENTITIES];
static uint32_t regen_value_next_update[MAX_ENTITIES];
static uint32_t regen_visual_next_update[MAX_ENTITIES];
static void const *regen_value_ability_data[MAX_ENTITIES];
static timedAuraSource_t timed_aura_sources[MAX_ENTITIES * TIMED_AURA_COUNT];
static uint32_t timed_aura_source_count;

static float aura_cache[MAX_ENTITIES][sizeof(aura_cache_keys) / sizeof(*aura_cache_keys)];
typedef struct {
    auraAbilityRef_t ability;
    uint32_t serial;
    uint16_t number;
} auraCachedSource_t;

/* Friendly aura bonuses with measured linger expire at the second missing check. */
static uint8_t aura_cache_misses[MAX_ENTITIES][sizeof(aura_cache_keys) / sizeof(*aura_cache_keys)];
static auraCachedSource_t aura_cache_src[MAX_ENTITIES][HERO_AURA_CACHE_KEYS];
static uint32_t aura_cache_serial[MAX_ENTITIES];
static bool aura_cache_hard[MAX_ENTITIES]; /* the recipient or ability data changed */
static bool aura_cache_potion_hidden[MAX_ENTITIES]; /* only Brilliance is cached for this recipient */
static uint32_t aura_cache_owner_seen[MAX_ENTITIES], aura_cache_owner_generation; /* ability/item ownership */
static uint32_t aura_cache_next_update[MAX_ENTITIES];
static uint32_t aura_removed[MAX_ENTITIES]; /* bit per auraOwnedSlot_t: cleared by script until the next regular check */
static uint32_t aura_cache_generation[MAX_ENTITIES];
static uint32_t aura_cache_last_time = UINT_MAX;
#ifdef BZ_TESTS
static uint32_t test_hero_aura_alias_resolves;
void S_TestResetHeroAuraAliasResolves(void) { test_hero_aura_alias_resolves = 0; }
uint32_t S_TestHeroAuraAliasResolves(void) { return test_hero_aura_alias_resolves; }
#endif

/* Invalidate deadlines when a new map or test resets the simulation clock. */
static void aura_cache_update_time(void) {
    if (level.time < aura_cache_last_time) {
        memset(regen_value_next_update, 0, sizeof(regen_value_next_update));
        memset(regen_visual_next_update, 0, sizeof(regen_visual_next_update));
        memset(regen_value_ability_data, 0, sizeof(regen_value_ability_data));
        memset(aura_cache_next_update, 0, sizeof(aura_cache_next_update));
        memset(aura_cache_generation, 0, sizeof(aura_cache_generation));
        memset(aura_cache_hard, 1, sizeof(aura_cache_hard)); /* no value lingers into another map or test */
        S_AuraArtForget();
        memset(spiked_barricades_fx, 0, sizeof(spiked_barricades_fx));
    }
    aura_cache_last_time = level.time;
}

/* Cairne's TFT Endurance Aura row is a concrete hero alias. Keep its family
 * identity even when a data source omits or fails to resolve the `code=AOae`
 * ancestry at runtime. Likewise ACac, the creeps' Command Aura, belongs to AOac
 * with or without its code column: both put BOac on a unit. */
static bool aura_alias_matches_base(uint32_t alias, uint32_t base_code) {
    return alias == base_code || G_AbilityCode(alias) == base_code ||
        (base_code == ID_ENDURANCE_AURA && alias == MAKEFOURCC('A','O','r','2')) ||
        (base_code == ID_COMMAND_AURA_NEUTRAL && (alias == ID_COMMAND_AURA || G_AbilityCode(alias) == ID_COMMAND_AURA));
}

/* Shared owned-alias resolver: actual rawcode plus actual rank for base_code,
 * across native abilList, runtime-added abilities (honoring removals) and
 * ranked hero slots, via the authored code mapping. Fix (#3238): an ability of the type or of a script counted as
 * level 1 whatever SetUnitAbilityLevel had set, so Custom Hero Line War's 200% armour aura gave 125%. */
abilityAliasRef_t S_ResolveAbilityAlias(edict_t *ent, uint32_t base_code) {
    abilityAliasRef_t result = {0};
    char alias_name[5] = {0};
    if (!ent || !base_code) return result;
    if (ent->data.UnitAbilities && ent->data.UnitAbilities->abilList) {
        PARSE_LIST(ent->data.UnitAbilities->abilList, token, parse_segment) {
            uint32_t alias = 0;
            if (strlen(token) != 4 || !G_ActorHasSkill(ent, token)) continue;
            memcpy(&alias, token, sizeof(alias));
            uint32_t const raw = alias;
            alias = S_EngineeringResolve(ent, alias);
            if (aura_alias_matches_base(alias, base_code)) {
                result.alias = alias;
                result.level = G_AbilityRank(ent, raw);
                return result;
            }
        }
    }
    FOR_LOOP(i, (ent->unit_state ? ARRAY_COUNT(ent->unit_state->overrides.added) : 0)) {
        uint32_t const raw = ent->unit_state->overrides.added[i];
        uint32_t alias;
        if (!raw) continue;
        memcpy(alias_name, &raw, 4);
        if (!G_ActorHasSkill(ent, alias_name)) continue;
        alias = S_EngineeringResolve(ent, raw);
        if (aura_alias_matches_base(alias, base_code)) {
            result.alias = alias;
            result.level = G_AbilityRank(ent, raw);
            return result;
        }
    }
    FOR_LOOP(i, ent->unit_state ? MAX_HERO_ABILITIES : 0) {
        heroability_t const *hero = ent->unit_state->ranks + i;
        uint32_t const alias = hero->level ? S_EngineeringResolve(ent, hero->code) : 0;
        if (alias && aura_alias_matches_base(alias, base_code)) {
            result.alias = alias;
            result.level = hero->level;
            return result;
        }
    }
    { uint32_t contained[32];
      uint32_t const n = S_SpellBookCollectContained(ent, contained, sizeof(contained) / sizeof(contained[0]));
      FOR_LOOP(i, n) {
          uint32_t const alias = S_EngineeringResolve(ent, contained[i]);
          if (aura_alias_matches_base(alias, base_code)) {
              result.alias = alias;
              result.level = MAX(1u, G_UnitAbilityLevel(ent, alias));
              return result;
          }
      }
    }
    /* The Lion Horn is a source of Devotion Aura even though AIad's raw
     * parent is `aura`, not AHad. Only inspect inventory for this concrete
     * aura family; unrelated item abilities are not innate unit skills. */
    if (base_code == ID_DEVOTION_AURA && G_InventoryCanUseItems(ent)) {
        FOR_LOOP(i, G_InventoryCapacity(ent)) {
            edict_t *item = G_InventoryItem(ent, i);
            cstring_t list = G_ItemAbilityList(item);
            if (!list) continue;
            PARSE_LIST(list, token, parse_segment) {
                if (strlen(token) != 4) continue;
                uint32_t const alias = FS_SLKKey(token);
                abilityitem_t const entry = S_AbilityItem(alias);
                if (entry.ability && entry.ability->proc == CAbilityAuraDevotion) {
                    result.alias = alias;
                    result.level = 1;
                    return result;
                }
            }
        }
    }
    return result;
}

static auraAbilityRef_t actor_aura_ability(edict_t *ent, uint32_t base_code) {
#ifdef BZ_TESTS
    test_hero_aura_alias_resolves++;
#endif
    abilityAliasRef_t resolved = S_ResolveAbilityAlias(ent, base_code);
    auraAbilityRef_t result = { resolved.alias, resolved.level };
    return result;
}

/* AbilityData ancestry depends on the rawcode and data generation, not on
 * the owning unit. Cache both positive and negative aura-family classifications
 * across provider updates while keeping ownership/ranks live every frame.
 * A code may match its rawcode family AND a different inherited base family;
 * using a bitmask preserves S_ResolveAbilityAlias's per-family precedence. */
#define AURA_FAMILY_CLASS_CACHE_SIZE 256u
typedef struct {
    uint32_t alias, generation, family_mask;
    bool valid;
} auraFamilyClassEntry_t;
static auraFamilyClassEntry_t aura_family_class_cache[AURA_FAMILY_CLASS_CACHE_SIZE];

#ifdef BZ_TESTS
static uint32_t test_aura_class_resolves, test_aura_ownership_checks;
static bool test_aura_owned_cache_enabled;
void S_TestResetAuraClassificationCache(void) {
    memset(aura_family_class_cache, 0, sizeof(aura_family_class_cache));
    test_aura_class_resolves = test_aura_ownership_checks = 0;
}
uint32_t S_TestAuraClassResolves(void) { return test_aura_class_resolves; }
uint32_t S_TestAuraOwnershipChecks(void) { return test_aura_ownership_checks; }
void S_TestUseAuraOwnershipCache(bool enabled) { test_aura_owned_cache_enabled = enabled, S_AuraScanReset(); }
#endif

static uint32_t aura_owned_family_mask(uint32_t alias) {
    uint32_t hash, base, mask = 0;
    uint32_t const generation = G_AbilityDataGeneration();
    auraFamilyClassEntry_t *entry;
    if (!alias) return 0;
    hash = alias * 0x9e3779b1u;
    hash ^= hash >> 16;
    entry = &aura_family_class_cache[hash & (AURA_FAMILY_CLASS_CACHE_SIZE - 1u)];
    if (entry->valid && entry->alias == alias && entry->generation == generation)
        return entry->family_mask;
#ifdef BZ_TESTS
    test_aura_class_resolves++;
#endif
    base = G_AbilityCode(alias);
    /* AIad and custom item Devotion auras have code=aura, not AHad. */
    { abilityitem_t const item = S_AbilityItem(alias);
      if (item.ability && item.ability->proc == CAbilityAuraDevotion)
          mask |= 1u << AURA_OWNED_DEVOTION; }
    FOR_LOOP(i, AURA_OWNED_COUNT) {
        if (aura_alias_matches_base(alias, aura_owned_codes[i]) || aura_owned_codes[i] == base)
            mask |= 1u << i;
    }
    *entry = (auraFamilyClassEntry_t){ alias, generation, mask, true };
    return mask;
}

/* Record only the matched families, preserving the first matching alias in
 * native -> runtime-added -> ranked hero order. */
static void aura_record_owned_alias(auraAbilityRef_t resolved[AURA_OWNED_COUNT],
                                    uint32_t alias, uint32_t level, uint32_t mask) {
    while (mask) {
        uint32_t const i = (uint32_t)__builtin_ctz(mask);
        mask &= mask - 1;
        if (!resolved[i].alias) {
            resolved[i].alias = alias;
            resolved[i].level = level;
        }
    }
}

/* Filter unrelated abilities before costly live ownership tests. This resolver
 * is the cache-miss path; its result is invalidated when ownership changes. */
static void aura_resolve_owned_abilities_uncached(edict_t *ent, auraAbilityRef_t resolved[AURA_OWNED_COUNT]) {
    char alias_name[5] = {0};
    memset(resolved, 0, sizeof(*resolved) * AURA_OWNED_COUNT);
    if (!ent) return;
#ifdef BZ_TESTS
    test_hero_aura_alias_resolves++;
#endif
    /* Entities without unit ability metadata or unit state cannot contribute
     * authored, inventory, runtime-added, or ranked aura abilities. They are
     * common in large maps (for example destructables), so avoid inventory
     * and override probes for them during the per-frame provider scan. */
    if (!ent->data.UnitAbilities && !ent->unit_state) return;
    if (ent->data.UnitAbilities && ent->data.UnitAbilities->abilList) {
        PARSE_LIST(ent->data.UnitAbilities->abilList, token, parse_segment) {
            uint32_t alias = 0, mask;
            if (strlen(token) != 4) continue;
            memcpy(&alias, token, sizeof(alias));
            uint32_t const raw = alias;
            alias = S_EngineeringResolve(ent, alias);
            mask = aura_owned_family_mask(alias);
            if (!mask) continue;
#ifdef BZ_TESTS
            test_aura_ownership_checks++;
#endif
            if (G_ActorHasSkill(ent, token))
                aura_record_owned_alias(resolved, alias, G_AbilityRank(ent, raw), mask);
        }
    }
    FOR_LOOP(i, (ent->unit_state ? ARRAY_COUNT(ent->unit_state->overrides.added) : 0)) {
        uint32_t const raw = ent->unit_state->overrides.added[i];
        uint32_t alias, mask;
        if (!raw) continue;
        alias = S_EngineeringResolve(ent, raw);
        mask = aura_owned_family_mask(alias);
        if (!mask) continue;
        memcpy(alias_name, &raw, 4);
#ifdef BZ_TESTS
        test_aura_ownership_checks++;
#endif
        if (G_ActorHasSkill(ent, alias_name))
            aura_record_owned_alias(resolved, alias, G_AbilityRank(ent, raw), mask);
    }
    /* Item-owned aura abilities require physical inventory state. Most map
     * units have no inventory component; skip the inventory ability/data
     * lookup entirely for them during the per-frame aura provider scan. */
    if (ent->inventory && G_InventoryCanUseItems(ent)) {
        FOR_LOOP(slot, G_InventoryCapacity(ent)) {
            edict_t *item = G_InventoryItem(ent, slot);
            cstring_t abilities = item ? G_ItemAbilityList(item) : NULL;
            if (!abilities) continue;
            PARSE_LIST(abilities, token, parse_segment) {
                uint32_t alias = 0, mask;
                if (strlen(token) != 4) continue;
                memcpy(&alias, token, sizeof(alias));
                mask = aura_owned_family_mask(alias);
                if (mask) aura_record_owned_alias(resolved, alias, 1, mask);
            }
        }
    }
    FOR_LOOP(i, (ent->unit_state ? MAX_HERO_ABILITIES : 0)) {
        heroability_t const *hero = ent->unit_state->ranks + i;
        if (hero->level) {
            uint32_t const alias = S_EngineeringResolve(ent, hero->code);
            uint32_t const mask = aura_owned_family_mask(alias);
            if (mask) aura_record_owned_alias(resolved, alias, hero->level, mask);
        }
    }
    { uint32_t contained[32];
      uint32_t const n = S_SpellBookCollectContained(ent, contained, sizeof(contained) / sizeof(contained[0]));
      FOR_LOOP(i, n) {
          uint32_t const alias = S_EngineeringResolve(ent, contained[i]);
          uint32_t const mask = aura_owned_family_mask(alias);
          if (mask) aura_record_owned_alias(resolved, alias, MAX(1u, G_UnitAbilityLevel(ent, alias)), mask);
      }
    }
}

static void aura_resolve_owned_abilities(edict_t *ent, auraAbilityRef_t resolved[AURA_OWNED_COUNT]) {
#ifdef BZ_TESTS
    if (!test_aura_owned_cache_enabled) {
        aura_resolve_owned_abilities_uncached(ent, resolved);
        return;
    }
#endif
    auraOwnedAbilityCacheEntry_t *entry;
    uint32_t index, ability_generation, ownership_generation;
    cstring_t ability_list;

    if (!ent || ent->s.number >= MAX_ENTITIES || !g_edicts || g_edicts + ent->s.number != ent) {
        aura_resolve_owned_abilities_uncached(ent, resolved);
        return;
    }
    index = ent->s.number;
    ability_generation = G_AbilityDataGeneration();
    ownership_generation = aura_owned_ability_generation[index];
    ability_list = ent->data.UnitAbilities ? ent->data.UnitAbilities->abilList : NULL;
    entry = aura_owned_ability_cache + index;
    if (entry->valid && entry->unit == ent && entry->spawn_time == ent->spawn_time &&
        entry->class_id == ent->class_id && entry->unit_state == ent->unit_state &&
        entry->unit_abilities == ent->data.UnitAbilities && entry->ability_list == ability_list &&
        entry->ability_generation == ability_generation &&
        entry->global_generation == aura_owned_ability_global_generation &&
        entry->ownership_generation == ownership_generation) {
        memcpy(resolved, entry->owned, sizeof(entry->owned));
        return;
    }

    aura_resolve_owned_abilities_uncached(ent, resolved);
    entry->unit = ent;
    entry->spawn_time = ent->spawn_time;
    entry->class_id = ent->class_id;
    entry->unit_state = ent->unit_state;
    entry->unit_abilities = ent->data.UnitAbilities;
    entry->ability_list = ability_list;
    entry->ability_generation = ability_generation;
    entry->ownership_generation = ownership_generation;
    entry->global_generation = aura_owned_ability_global_generation;
    memcpy(entry->owned, resolved, sizeof(entry->owned));
    entry->valid = true;
}

#ifdef BZ_TESTS
/* Regression oracle: the indexed discovery must agree with the original
 * standalone resolver for every aura family, including alias/rawcode rank. */
bool S_TestAuraDiscoveryMatchesResolver(edict_t *ent) {
    auraAbilityRef_t resolved[AURA_OWNED_COUNT];
    aura_resolve_owned_abilities(ent, resolved);
    FOR_LOOP(i, HERO_AURA_CACHE_KEYS) {
        if (aura_cache_keys[i].code != aura_owned_codes[aura_combat_owned_slots[i]]) return false;
    }
    FOR_LOOP(i, AURA_OWNED_COUNT) {
        abilityAliasRef_t const expected = S_ResolveAbilityAlias(ent, aura_owned_codes[i]);
        if (resolved[i].alias != expected.alias || resolved[i].level != expected.level)
            return false;
    }
    return true;
}
#endif

static auraAbilityRef_t unit_ability_with_proc(edict_t *ent, abilityProc_t proc) {
    auraAbilityRef_t result = {0};
    char alias_name[5] = {0};
    if (!ent || !proc) return result;
    if (ent->data.UnitAbilities && ent->data.UnitAbilities->abilList) {
        PARSE_LIST(ent->data.UnitAbilities->abilList, token, parse_segment) {
            uint32_t alias = 0;
            abilityitem_t item;
            if (strlen(token) != 4 || !G_ActorHasSkill(ent, token)) continue;
            memcpy(&alias, token, sizeof(alias));
            uint32_t const raw = alias;
            alias = S_EngineeringResolve(ent, alias);
            item = S_AbilityItem(alias);
            if (item.ability && item.ability->proc == proc) {
                result.alias = alias; result.level = G_AbilityRank(ent, raw); return result;
            }
        }
    }
    FOR_LOOP(i, (ent->unit_state ? ARRAY_COUNT(ent->unit_state->overrides.added) : 0)) {
        uint32_t const raw = ent->unit_state->overrides.added[i];
        uint32_t alias;
        abilityitem_t item;
        if (!raw) continue;
        memcpy(alias_name, &raw, 4);
        if (!G_ActorHasSkill(ent, alias_name)) continue;
        alias = S_EngineeringResolve(ent, raw);
        item = S_AbilityItem(alias);
        if (item.ability && item.ability->proc == proc) {
            result.alias = alias; result.level = G_AbilityRank(ent, raw); return result;
        }
    }
    FOR_LOOP(i, ent->unit_state ? MAX_HERO_ABILITIES : 0) {
        heroability_t const *hero = ent->unit_state->ranks + i;
        uint32_t alias;
        abilityitem_t item;
        if (!hero->level) continue;
        alias = S_EngineeringResolve(ent, hero->code);
        item = S_AbilityItem(alias);
        if (item.ability && item.ability->proc == proc) {
            result.alias = alias; result.level = hero->level; return result;
        }
    }
    return result;
}

static auraAbilityRef_t mana_shield_ability(edict_t *ent) {
    auraAbilityRef_t ref = actor_aura_ability(ent, ID_MANA_SHIELD);
    return ref.alias ? ref : unit_ability_with_proc(ent, CAbilityManaShield);
}

/* Retail's Brilliance recipient keeps its buff and mana bonus under item invisibility (#1771).
 * RF_HIDDEN also covers units held outside the world, so identify the item status and keep those exclusions. */
static bool brilliance_item_concealed(edict_t const *unit) {
    FOR_LOOP(i, unit->unit_state ? MAX_UNIT_STATUSES : 0) {
        heroabilitystatus_t const *status = unit->unit_state->statuses + i;
        if (!status->level || !status->data || G_AbilityCode(status->data) != ID_ITEM_INVIS) continue;
        return G_UnitIsWorldActive(unit) && !(unit->svflags & SVF_NOCLIENT) &&
               !G_UnitHasFlag(unit, UNIT_FLAG_TRAINING) && !S_GoldMineWorkerIsInside(unit) &&
               !(G_UnitHasFlag(unit, UNIT_FLAG_PAUSED) && S_CargoTransportForUnit(unit));
    }
    return false;
}

/* Fog and detection are viewer state. The Brilliance exception applies only to its recipient. */
static bool aura_unit_active(edict_t const *unit, bool allow_hidden) {
    return unit && unit->inuse && !M_IsDead(unit) &&
           !(unit->svflags & (SVF_STATIC_SCENERY | SVF_OWNER_ONLY)) &&
           !G_GetConstruction(unit) &&
           (!(unit->s.renderfx & RF_HIDDEN) || allow_hidden) &&
           !(unit->aiflags & AI_ILLUSION) &&
           !S_UnitPolymorphed(unit) && !S_UnitIsCycloned(unit) &&
           !S_PermanentInvisibilityActive(unit) && !S_GhostActive(unit) && !S_ShadowMeldActive(unit);
}

bool S_AuraUnitActive(edict_t const *unit) { return aura_unit_active(unit, false); }

static bool hero_aura_recipient_active(edict_t const *unit, uint32_t code) {
    bool const potion = code == ID_BRILLIANCE && (unit->s.renderfx & RF_HIDDEN) && brilliance_item_concealed(unit);
    return aura_unit_active(unit, potion);
}

bool S_DevotionAuraSourceActive(edict_t const *unit) {
    if (S_AuraUnitActive(unit)) return true;
    return G_UnitHasFlag(unit, UNIT_FLAG_SCRIPT_HIDDEN) &&
           G_UnitIsWorldActive(unit) && !(unit->svflags & SVF_NOCLIENT) &&
           !G_UnitHasFlag(unit, UNIT_FLAG_TRAINING) && !G_IsDeferredFree(unit) &&
           !S_UnitHasInvisibilityState(unit) && !S_GoldMineWorkerIsInside(unit) &&
           !S_CargoTransportForUnit(unit) && aura_unit_active(unit, true);
}

static bool aura_target_has_token(cstring_t targets, cstring_t full, cstring_t short_name) {
    char token[32];
    cstring_t cursor = targets;

    while (cursor && *cursor) {
        size_t len = 0;
        while (*cursor == ',' || isspace((unsigned char)*cursor)) cursor++;
        while (*cursor && *cursor != ',' && len + 1 < sizeof(token)) token[len++] = *cursor++;
        while (len && isspace((unsigned char)token[len - 1])) len--;
        token[len] = '\0';
        if (!strcasecmp(token, full) || (short_name && !strcasecmp(token, short_name))) return true;
        while (*cursor && *cursor != ',') cursor++;
    }
    return false;
}

static bool aura_allows_target(edict_t *source, edict_t *target, cstring_t targets) {
    bool is_self, is_friend, is_enemy, is_neutral;
    bool const wants_vulnerability = aura_target_has_token(targets, "vulnerable", "vuln") ||
        aura_target_has_token(targets, "invulnerable", "invu");

    /* Fix (#2931): `friend` and `neutral` are the alliance's words (S_TargetSides). 1.29.2's Devotion Aura passed by a
     * unit of a player the source's is only passive to, whom it reached here. */
    uint32_t const sides = S_TargetSides(source, target);
    is_self = source == target;
    is_friend = (sides & BZ_TARG_BIT(TARG_FRIEND)) != 0;
    is_enemy = (sides & BZ_TARG_BIT(TARG_ENEMIES)) != 0;
    is_neutral = (sides & BZ_TARG_BIT(TARG_NEUTRAL)) != 0;
    bool const wants_relation = aura_target_has_token(targets, "friend", "frie") ||
        aura_target_has_token(targets, "allies", "alli") ||
        aura_target_has_token(targets, "enemy", "enem") ||
        aura_target_has_token(targets, "enemies", NULL) ||
        aura_target_has_token(targets, "neutral", "neut") ||
        aura_target_has_token(targets, "self", NULL);

    if (!targets || !*targets) return true;
    if (aura_target_has_token(targets, "dead", NULL)) return false;
    if (aura_target_has_token(targets, "notself", "nots") && is_self) return false;
    if (aura_target_has_token(targets, "hero", NULL) && !G_UnitIsHero(target)) return false;
    /* "player": only units owned by the aura source's player. */
    if (aura_target_has_token(targets, "player", "play") && target->s.player != source->s.player) return false;
    if (aura_target_has_token(targets, "nonhero", "nonh") && G_UnitIsHero(target)) return false;
    if (aura_target_has_token(targets, "mechanical", "mech") && !G_UnitIsMechanical(target)) return false;
    if (aura_target_has_token(targets, "organic", "orga") && G_UnitIsMechanical(target)) return false;
    if (aura_target_has_token(targets, "structure", "stru") && !G_UnitIsStructure(target)) return false;
    /* WC3 target lists may name both vulnerability classes; that means either
     * class is accepted, not that both conditions must hold. */
    if (wants_vulnerability &&
        !((aura_target_has_token(targets, "vulnerable", "vuln") && !S_UnitInvulnerable(target)) ||
          (aura_target_has_token(targets, "invulnerable", "invu") && S_UnitInvulnerable(target)))) return false;
    if ((aura_target_has_token(targets, "air", NULL) || aura_target_has_token(targets, "ground", "grou")) &&
        !(aura_target_has_token(targets, "air", NULL) && G_UnitTargetType(target) == TARG_AIR) &&
        !(aura_target_has_token(targets, "ground", "grou") &&
          (G_UnitTargetType(target) == TARG_GROUND ||
           G_UnitTargetType(target) == TARG_MECHANICAL ||
           G_UnitTargetType(target) == TARG_ORGANIC))) return false;
    /* Fix (#3108): the carrier was its own friend. 1.29.2 gives a hurt Footman with Aoar or Aabr, whose rows name no
     * `self`, neither buff nor life (aura-recipient-rules.j); the hero auras all name it. */
    if (wants_relation &&
        !(aura_target_has_token(targets, "self", NULL) && is_self) &&
        !(!is_self && (aura_target_has_token(targets, "friend", "frie") || aura_target_has_token(targets, "allies", "alli")) && is_friend) &&
        !((aura_target_has_token(targets, "enemy", "enem") || aura_target_has_token(targets, "enemies", NULL)) && is_enemy) &&
        !(aura_target_has_token(targets, "neutral", "neut") && is_neutral)) return false;
    return true;
}

/* Whether the source's row reaches the unit: its Area to the unit's edge, its targs and the side it works on.
 * Fix (#3108): the distance was taken to the unit's centre. With Area 900, 1.29.2 buffs a Footman (collision 31) at 929
 * and not at 933, an Abomination (48) at 946 and not at 950; Slow Aura and Aoar likewise (aura-recipient-rules.j). */
bool S_AuraReaches(edict_t *source, edict_t *unit, abilityLevel_t const *row, bool enemy) {
    return (enemy ? S_SpellIsEnemy(source, unit) : S_SpellIsFriend(source, unit)) &&
           Vector2_distance(&source->s.origin2, &unit->s.origin2) <= row->area + MAX(0.0f, unit->collision) &&
           aura_allows_target(source, unit, row->targs);
}

bool S_FriendlyAuraReaches(edict_t *source, edict_t *recipient, abilityLevel_t const *row) {
    return S_AuraReaches(source, recipient, row, false);
}

static bool aura_attack_is_ranged(unitAttack_t const *attack) {
    if (attack->weapon == WPN_INSTANT) return attack->range > 128.0f;
    return attack->weapon == WPN_ARTILLERY || attack->weapon == WPN_ALINE ||
           attack->weapon == WPN_MISSILE || attack->weapon == WPN_MSPLASH ||
           attack->weapon == WPN_MBOUNCE || attack->weapon == WPN_MLINE;
}

/* Whether the unit has a weapon the aura helps. Trueshot, Command Aura and War Drums share one class: DataB (Melee
 * Bonus) and DataC (Ranged Bonus) say which. Fix (#3108): the rawcode decided, so a Trueshot with Melee Bonus helped
 * Riflemen, and Command Aura and War Drums helped wards, towers and a unit without Attack; a weapon weapsOn leaves off,
 * like the Paladin's second one, counted too. 1.29.2 gives none of them the buff (aura-recipient-rules.j). */
bool S_AuraAttackAllows(edict_t const *unit, uint32_t base_code, abilityLevel_t const *row) {
    bool const vampiric = base_code == ID_VAMPIRIC_AURA;
    bool melee = false, ranged = false;
    if (!vampiric && base_code != ID_TRUESHOT_AURA && base_code != ID_COMMAND_AURA &&
        base_code != ID_COMMAND_AURA_NEUTRAL && base_code != ID_WAR_DRUMS) return true;
    if (!unit->unit_state || G_UnitIsStructure(unit)) return false;
    unitAttack_t const *attacks[] = { &unit->unit_state->attack1, &unit->unit_state->attack2 };
    uint32_t const enabled = S_UnitWeaponsOn(unit);
    FOR_LOOP(i, 2) {
        if (!(enabled & (1u << i))) continue;
        melee |= S_AttackProfileIsMelee(attacks[i]);
        ranged |= aura_attack_is_ranged(attacks[i]);
    }
    if (vampiric) return melee;
    return (melee && row->data[1].number != 0.0f) || (ranged && row->data[2].number != 0.0f);
}

static regenerationAuraInfo_t regen_value_cache[MAX_ENTITIES][REGEN_FAMILY_COUNT][REGEN_VALUE_COUNT];

/* Ability and inventory ownership can change within a frame. Invalidate the
 * affected unit's resolved list and refresh recipients without waiting for the
 * periodic aura-value deadline; a friendly aura that refresh finds gone stays to the 2 s checks (aura_cache_linger). */
void S_AuraProviderOwnershipChanged(edict_t *unit) {
    if (unit && unit->s.number < MAX_ENTITIES && g_edicts &&
        g_edicts + unit->s.number == unit) {
        if (++aura_owned_ability_generation[unit->s.number] == 0) {
            memset(aura_owned_ability_generation, 0, sizeof(aura_owned_ability_generation));
            memset(aura_owned_ability_cache, 0, sizeof(aura_owned_ability_cache));
            aura_owned_ability_generation[unit->s.number] = 1;
            S_AuraScanReset(); /* every unit's resolved auras are stale: walk them all */
        }
        /* Rescanned with the edicts that may provide (s_aura_scan.c), not with all of them: a full walk per spawned
         * creep was a quarter of a DotA wave tick (#2166). It used to set regen_cache_frame as below. */
        regen_scan_dirty = true, S_AuraScanTouch(unit, false);
        S_TimedAuraOwnershipChanged(unit);
    } else {
        if (++aura_owned_ability_global_generation == 0) {
            memset(aura_owned_ability_cache, 0, sizeof(aura_owned_ability_cache));
            aura_owned_ability_global_generation = 1;
        }
        regen_cache_frame = UINT_MAX;
        S_AuraScanReset(); /* every unit's resolved auras are stale: walk them all */
    }
    aura_cache_owner_generation++;
    memset(regen_value_next_update, 0, sizeof(regen_value_next_update));
    memset(regen_visual_next_update, 0, sizeof(regen_visual_next_update));
}

void G_ResetHeroPassiveCaches(void) {
    S_ResetTimedAuras();
    timed_aura_source_count = 0;
    S_AuraArtReset();
    memset(regen_sources, 0, sizeof(regen_sources));
    memset(aura_owned_ability_cache, 0, sizeof(aura_owned_ability_cache));
    memset(aura_owned_ability_generation, 0, sizeof(aura_owned_ability_generation));
    aura_owned_ability_global_generation = 1;
    regen_source_count = 0;
    regen_cache_frame = UINT_MAX;
    regen_cache_generation = UINT_MAX;
    regen_scan_dirty = false;
    S_AuraScanReset();
    regen_overlay_rows = 0;
    memset(regen_value_cache, 0, sizeof(regen_value_cache));
    memset(regen_value_next_update, 0, sizeof(regen_value_next_update));
    memset(regen_visual_next_update, 0, sizeof(regen_visual_next_update));
    memset(regen_value_ability_data, 0, sizeof(regen_value_ability_data));
    memset(aura_cache, 0, sizeof(aura_cache));
    memset(aura_removed, 0, sizeof(aura_removed));
    memset(aura_cache_misses, 0, sizeof(aura_cache_misses));
    memset(aura_cache_src, 0, sizeof(aura_cache_src));
    memset(aura_cache_serial, 0, sizeof(aura_cache_serial));
    memset(aura_cache_hard, 0, sizeof(aura_cache_hard));
    memset(aura_cache_potion_hidden, 0, sizeof(aura_cache_potion_hidden));
    memset(aura_cache_owner_seen, 0, sizeof(aura_cache_owner_seen));
    aura_cache_owner_generation = 0;
    memset(aura_cache_next_update, 0, sizeof(aura_cache_next_update));
    memset(aura_cache_generation, 0, sizeof(aura_cache_generation));
    aura_cache_last_time = UINT_MAX;
#ifdef BZ_TESTS
    S_TestResetHeroAuraAliasResolves();
#endif
}

uint32_t S_AuraBuffCode(cstring_t buff_id) {
    uint32_t code = 0;
    if (buff_id && strlen(buff_id) >= 4) memcpy(&code, buff_id, 4);
    return code;
}

static void record_timed_aura(edict_t *source, auraAbilityRef_t ability, timedAuraFamily_t family) {
    if (S_TimedAuraSourceOwns(source, ability.alias))
        timed_aura_sources[timed_aura_source_count++] = MAKE(timedAuraSource_t,
            .unit = source, .alias = ability.alias, .rank = ability.level, .family = family);
}

/* One in-use edict's provider entry: appended to regen_sources when it owns any aura. An edict with neither unit
 * ability metadata nor unit state resolves to no aura (aura_resolve_owned_abilities_uncached), and most of a large
 * map's edicts are such destructables, so they skip the resolver and its cache lookup. */
static void regen_aura_record_source(edict_t *source) {
    auraProvider_t *entry = regen_sources + regen_source_count;
    bool owns = false;
    if ((!source->data.UnitAbilities && !source->unit_state) || (source->svflags & SVF_OWNER_ONLY)) return;
    aura_resolve_owned_abilities(source, entry->owned);
    entry->source = source;
    record_timed_aura(source, entry->owned[AURA_OWNED_DEVOTION], TIMED_AURA_DEVOTION);
    record_timed_aura(source, entry->owned[AURA_OWNED_ENDURANCE], TIMED_AURA_JANGGO);
    FOR_LOOP(i, AURA_OWNED_COUNT) if (entry->owned[i].alias) owns = true;
    if (!owns) return;
    entry->active = S_AuraUnitActive(source);
    regen_source_count++;
}

/* One in-use edict of the scan (s_aura_scan.c). Only unit ability metadata or unit state (regen_aura_record_source)
 * and an aura art rawcode (S_AuraArtBind) give it a part in the scan: none, and nothing done, without. A
 * provider, or an aura effect whose binding may change, is hot; a unit owning no aura is cold. */
static auraScanClass_t regen_aura_visit(edict_t *ent) {
    uint32_t const count = regen_source_count;
    bool const effect = S_IsAuraArtCode(ent->summon_ability);
    if ((!ent->data.UnitAbilities && !ent->unit_state && !effect) || (ent->svflags & SVF_OWNER_ONLY))
        return AURA_SCAN_NONE;
    regen_aura_record_source(ent);
    if (effect) S_AuraArtBind(ent);
    return effect || regen_source_count != count ? AURA_SCAN_HOT : AURA_SCAN_COLD;
}

/* Discover aura providers once per simulation frame; target checks still run
 * per unit because range, alliances, and invulnerability are live. Every
 * overlay and source-art slot is written at a live edict's number, so only the
 * rows below the highest edict count seen since the last reset can hold a
 * pointer: clearing those, rather than all MAX_ENTITIES rows, and walking the
 * edicts once for providers and effects keeps the scan in proportion to the map
 * (#1268). Neither pass reads what the other writes, so one walk gives the same
 * entries in the same order. The walk visits only the edicts that can take part
 * (s_aura_scan.c): every creep spawned rescans, and walking every tree and
 * doodad each time was a quarter of a DotA creep-wave tick (#2166). */
static void regen_aura_cache_update(void) {
    uint32_t const ability_generation = G_AbilityDataGeneration();
    bool const listed = regen_cache_generation == ability_generation;
    if (listed && regen_cache_frame == level.framenum && !regen_scan_dirty)
        return;
    regen_scan_dirty = false;
    regen_source_count = 0;
    timed_aura_source_count = 0;
    regen_cache_frame = level.framenum;
    regen_cache_generation = ability_generation;
    regen_overlay_rows = MAX(regen_overlay_rows, (uint32_t)globals.num_edicts);
    S_AuraArtUnbind(regen_overlay_rows);
#ifdef BZ_TESTS
    S_AuraScanWalk(listed, test_aura_owned_cache_enabled, regen_aura_visit);
#else
    S_AuraScanWalk(listed, true, regen_aura_visit); /* a cold unit changes only through a touch (s_aura_scan.c) */
#endif
}

auraProvider_t const *S_AuraProviders(uint32_t *count) {
    regen_aura_cache_update();
    *count = regen_source_count;
    return regen_sources;
}

timedAuraSource_t const *S_TimedAuraSources(uint32_t *count) {
    regen_aura_cache_update();
    *count = timed_aura_source_count;
    return timed_aura_sources;
}

#ifdef BZ_TESTS
/* Regression oracle for s_aura_scan.c: the providers, their active flags and the effect bindings the last scan built
 * are what a full walk of the edicts builds now (#2166). Leaves the full walk's result in place. */
bool S_TestAuraScanMatchesFull(void) {
    size_t const size = S_TestAuraArtCopy(NULL);
    uint8_t *before = malloc(size), *after = malloc(size);
    auraProvider_t *saved = malloc(sizeof(regen_sources));
    uint32_t const count = regen_source_count;
    bool same = true;
    memcpy(saved, regen_sources, count * sizeof(*saved));
    S_TestAuraArtCopy(before);
    S_AuraScanReset();
    regen_cache_frame = UINT_MAX;
    regen_aura_cache_update();
    same &= count == regen_source_count;
    FOR_LOOP(i, MIN(count, regen_source_count)) {
        auraProvider_t const *a = saved + i, *b = regen_sources + i;
        same &= a->source == b->source && a->active == b->active && !memcmp(a->owned, b->owned, sizeof(a->owned));
    }
    S_TestAuraArtCopy(after);
    same &= !memcmp(before, after, size);
    free(before), free(after), free(saved);
    return same;
}

/* The providers this frame's scan found: a test checks it found the one it should without the oracle. */
uint32_t S_TestAuraProviderCount(void) { regen_aura_cache_update(); return regen_source_count; }
#endif

static regenFamily_t regen_family(uint32_t base_code) {
    if (base_code == ID_REGEN_LIFE_ORC) return REGEN_FAMILY_LIFE_ORC;
    if (base_code == ID_REGEN_LIFE_BLIGHT) return REGEN_FAMILY_LIFE_BLIGHT;
    return REGEN_FAMILY_MANA;
}

/* The regeneration families lead auraOwnedSlot_t in the same order. */
static auraAbilityRef_t regen_aura_ref(auraProvider_t const *entry, uint32_t base_code) {
    return entry->owned[AURA_OWNED_LIFE_ORC + regen_family(base_code)];
}

/* s_regen_grid.c walks this frame's provider snapshot for the Aoar (mana false) or Aarm family; NULL past its end,
 * and alias 0 for a source without that family. */
edict_t *S_RegenAuraSource(uint32_t index, bool mana, uint32_t *alias, uint32_t *lvl) {
    regen_aura_cache_update();
    if (index >= regen_source_count) return NULL;
    auraAbilityRef_t const ref = regen_aura_ref(regen_sources + index, mana ? ID_REGEN_MANA : ID_REGEN_LIFE_ORC);
    *alias = ref.alias, *lvl = ref.level;
    return regen_sources[index].source;
}

/* Whether a living, active source's regeneration row reaches the unit: its Area and its targs. */
bool S_RegenAuraReaches(edict_t *source, edict_t *unit, abilityLevel_t const *row) {
    return S_AuraUnitActive(source) && S_SpellIsAliveTarget(source) && S_AuraUnitActive(unit) &&
        Vector2_distance(&source->s.origin2, &unit->s.origin2) <= row->area + MAX(0.0f, unit->collision) &&
        aura_allows_target(source, unit, row->targs);
}

/* Aura of Blight (Aabr, the Obsidian Statue's) gives what the blight would: only undead, by unit type, whoever owns
 * them, and only where no blight heals them already. Fix (#3108): it healed every organic unit, on the blight too
 * (aura-recipient-rules.j, blight-* and undead-*). */
static bool blight_aura_helps(edict_t const *unit) {
    return G_UnitHasClassification(unit, WC3_UNIT_TYPE_UNDEAD) && !G_IsPointBlighted(&unit->s.origin2);
}

/* Resolve one regeneration aura directly from live providers for a cache refresh. */
static regenerationAuraInfo_t regen_aura_info_uncached(edict_t *unit, uint32_t base_code, bool use_maximum) {
    regenerationAuraInfo_t result = {0};

    if (base_code == ID_REGEN_LIFE_BLIGHT && !blight_aura_helps(unit)) return result;
    regen_aura_cache_update();
    FOR_LOOP(i, regen_source_count) {
        edict_t *source = regen_sources[i].source;
        auraAbilityRef_t const ability = regen_aura_ref(regen_sources + i, base_code);
        abilityLevel_t const *row;
        float amount;

        if (!ability.alias) continue;
        row = G_AbilityLevel(ability.alias, ability.level);
        if (!S_RegenAuraReaches(source, unit, row)) continue;
        amount = row->data[0].number;
        if (row->data[1].number != 0.0f && use_maximum)
            amount *= base_code == ID_REGEN_MANA ? unit->mana.max_value : unit->health.max_value;
        /* A grid source's value comes from the instances it gave (#1579); its art still shows while in reach. */
        if (base_code == ID_REGEN_LIFE_BLIGHT || !S_RegenGridSource(source)) result.live = MAX(result.live, amount);
        if (amount > result.amount) {
            cstring_t buff_id = row->buffID;
            if ((!buff_id || !*buff_id || !strcmp(buff_id, "-") || !strcmp(buff_id, "_")) &&
                ability.alias != base_code)
                buff_id = G_AbilityLevel(base_code, ability.level)->buffID;
            result.amount = amount;
            result.alias = ability.alias;
            result.buff = S_AuraBuffCode(buff_id);
            /* ANre has no BuffID and the stock sheet omits its Aarm base row. The mana aura's Barm
             * owns the recipient effect in NeutralAbilityFunc.txt, including FountainOfLifeLoop. */
            if (!result.buff && ability.alias == MAKEFOURCC('A','N','r','e'))
                result.buff = MAKEFOURCC('B','a','r','m');
        }
    }
    return result;
}

/* Return a recipient's cached regeneration aura value until the retail refresh deadline. */
static float regen_aura_bonus(edict_t *unit, uint32_t base_code, bool use_maximum) {
    regenFamily_t family;
    regenValue_t value;
    void const *ability_data;

    if (!unit || unit->s.number >= MAX_ENTITIES) return 0.0f;
    aura_cache_update_time();
    family = regen_family(base_code);
    value = use_maximum ? REGEN_VALUE_MAXIMUM : REGEN_VALUE_NORMAL;
    ability_data = G_AbilityData(ID_REGEN_LIFE_ORC);
    if (level.time >= regen_value_next_update[unit->s.number] ||
        regen_value_ability_data[unit->s.number] != ability_data) {
        memset(regen_value_cache[unit->s.number], 0, sizeof(regen_value_cache[unit->s.number]));
        regen_value_cache[unit->s.number][REGEN_FAMILY_LIFE_ORC][REGEN_VALUE_NORMAL] =
            regen_aura_info_uncached(unit, ID_REGEN_LIFE_ORC, false);
        regen_value_cache[unit->s.number][REGEN_FAMILY_LIFE_ORC][REGEN_VALUE_MAXIMUM] =
            regen_aura_info_uncached(unit, ID_REGEN_LIFE_ORC, true);
        regen_value_cache[unit->s.number][REGEN_FAMILY_LIFE_BLIGHT][REGEN_VALUE_NORMAL] =
            regen_aura_info_uncached(unit, ID_REGEN_LIFE_BLIGHT, false);
        regen_value_cache[unit->s.number][REGEN_FAMILY_LIFE_BLIGHT][REGEN_VALUE_MAXIMUM] =
            regen_aura_info_uncached(unit, ID_REGEN_LIFE_BLIGHT, true);
        regen_value_cache[unit->s.number][REGEN_FAMILY_MANA][REGEN_VALUE_NORMAL] =
            regen_aura_info_uncached(unit, ID_REGEN_MANA, false);
        regen_value_cache[unit->s.number][REGEN_FAMILY_MANA][REGEN_VALUE_MAXIMUM] =
            regen_aura_info_uncached(unit, ID_REGEN_MANA, true);
        regen_value_next_update[unit->s.number] = level.time + AURA_UPDATE_MS;
        regen_value_ability_data[unit->s.number] = ability_data;
    }
    /* The live sources' strongest, or the grid instances' sum when that is more (#1579: both families mix). */
    return MAX(regen_value_cache[unit->s.number][family][value].live,
               family == REGEN_FAMILY_LIFE_BLIGHT ? 0.0f : S_RegenGridAmount(unit, family == REGEN_FAMILY_MANA));
}

/* The family's strongest aura in reach, from the shared two-second snapshot. */
regenerationAuraInfo_t const *S_RegenAuraInfo(edict_t *unit, auraOwnedSlot_t slot) {
    regen_aura_bonus(unit, ID_REGEN_LIFE_ORC, true);
    return &regen_value_cache[unit->s.number][slot - AURA_OWNED_LIFE_ORC][REGEN_VALUE_MAXIMUM];
}

float S_RegenerationHealthAura(edict_t *unit) {
    return regen_aura_bonus(unit, ID_REGEN_LIFE_ORC, true) +
           regen_aura_bonus(unit, ID_REGEN_LIFE_BLIGHT, true);
}

float S_RegenerationManaAura(edict_t *unit) {
    return regen_aura_bonus(unit, ID_REGEN_MANA, true);
}

/* Gate ordinary presentation reconciliation independently from value refreshes. */
bool S_RegenerationAuraUpdateDue(edict_t *unit) {
    aura_cache_update_time();
    if (!unit || unit->s.number >= MAX_ENTITIES) return false;
    if (level.time < regen_visual_next_update[unit->s.number] &&
        !S_TimedAuraArtStale(unit)) return false;
    regen_visual_next_update[unit->s.number] = level.time + AURA_UPDATE_MS;
    return true;
}

/* Spikes are a research-owned model, not a permanent entity attribute.
 * Reconcile at the existing passive presentation cadence: research completion,
 * ownership transfer, save/load and new buildings require no serialized FX
 * state. Custom Aspi without Rosp does not receive the stock War Mill model. */
static void spiked_barricades_set_size(edict_t *effect, int32_t research_level) {
    cstring_t size_tag = research_level >= 3 ? "large" : research_level == 2 ? "medium" : NULL;
    cstring_t current = effect->animation_props ? effect->animation_props : "";
    if ((size_tag && !strcmp(current, size_tag)) || (!size_tag && !*current)) return;
    G_AddUnitAnimationProperties(effect, "medium large", false);
    if (size_tag) G_AddUnitAnimationProperties(effect, size_tag, true);
}

static void spiked_barricades_sync_effect(edict_t *unit) {
    edict_t *effect;
    bool enabled;
    int32_t research_level;
    cstring_t art;

    if (unit->s.number >= MAX_ENTITIES) return;
    effect = spiked_barricades_fx[unit->s.number];
    if (effect && (!effect->inuse || effect->owner != unit || effect->goalentity != unit ||
                   effect->damage != unit->spawn_time ||
                   effect->summon_ability != ID_SPIKED_BARRICADES))
        effect = NULL;
    research_level = G_SpikedBarricadesResearchLevel(unit);
    enabled = research_level > 0 &&
              !(unit->svflags & SVF_OWNER_ONLY) &&
              !G_GetConstruction(unit) && !G_BuildingIsUnsummoning(unit) &&
              !M_IsDead(unit);
    if (!enabled && effect) {
        spiked_barricades_fx[unit->s.number] = NULL;
        G_DestroyEffect(effect);
        return;
    }
    if (!enabled) return;
    /* SpikeBarrier.mdx authors progressively more protruding Stand variants.
     * Keep its Birth/Stand animation family and select the size with Required
     * Animation Names: base at level 1, Medium at level 2, Large at level 3. */
    if (effect) {
        spiked_barricades_set_size(effect, research_level);
        return;
    }
    /* A save can restore the presentation edict without restoring this
     * transient pointer cache. Reuse the linked model instead of doubling
     * the spikes on the building after the first passive update. */
    FILTER_EDICTS(existing, existing->owner == unit && existing->goalentity == unit &&
                  existing->damage == unit->spawn_time &&
                  existing->summon_ability == ID_SPIKED_BARRICADES &&
                  (existing->s.flags & EF_NOT_SELECTABLE)) {
        spiked_barricades_set_size(existing, research_level);
        spiked_barricades_fx[unit->s.number] = existing;
        return;
    }
    art = G_AbilityEffectArt(ID_SPIKED_BARRICADES, WC3_EFFECT_TARGET, 0);
    if (!W3_AssetPath(art))
        art = "Abilities\\Spells\\Orc\\SpikeBarrier\\SpikeBarrier.mdx";
    effect = G_SpawnModelEffect(art, NULL, unit, NULL, false);
    if (effect) {
        effect->owner = unit;
        effect->summon_ability = ID_SPIKED_BARRICADES;
        spiked_barricades_set_size(effect, research_level);
        spiked_barricades_fx[unit->s.number] = effect;
    }
}

/* Aura presentation is an ability-owned periodic update, reached through the
 * shared ability dispatcher rather than the physics implementation. */
void S_ClearDeadUnitPassiveEffects(edict_t *unit) {
    if (!unit || unit->s.number >= MAX_ENTITIES) return;
    uint32_t const n = unit->s.number;
    edict_t *spikes = spiked_barricades_fx[n];
    S_AuraArtUnitDied(unit);
    if (spikes && spikes->inuse && spikes->owner == unit && spikes->goalentity == unit) G_DestroyEffect(spikes);
    spiked_barricades_fx[n] = NULL;
    regen_visual_next_update[n] = 0;
}

void S_UpdateUnitPassiveEffects(edict_t *unit) {
    if (!unit || !unit->inuse || (unit->svflags & SVF_STATIC_SCENERY) || !unit->data.UnitBalance) return;
    S_UpdateRegenGrid(unit); /* each frame: the sources' 0.5 s checks fall on any frame */
    if (!S_RegenerationAuraUpdateDue(unit)) return;
    S_UpdateRegenerationAuraEffects(unit);
    S_UpdateHeroAuraEffects(unit);
    spiked_barricades_sync_effect(unit);
}

/* Refresh all combat aura families together so one recipient scan serves every consumer. */
/* What the source's research adds to one Data field of its aura. raud "Aura Data Bonus" adds the owner's research to
 * DataA of the ability the upgrade's code names: Upgraded War Drums (Rwdm, 0.1 on Aakb) makes the Kodo's 0.1 a 0.2.
 * It was not read before, and the research changed nothing. */
static float aura_upgrade_bonus(edict_t const *source, uint32_t alias, uint32_t data) {
    return data == 1 ? G_UnitUpgradeAbilityBonus(source, ID_UPGRADE_EFFECT_AURA_DATA, alias) : 0.0f;
}

typedef enum {
    AURA_DROP,
    AURA_KEEP_VALUE,
    AURA_KEEP_BUFF,
} auraLoss_t;

static auraLoss_t aura_loss(edict_t *unit, uint32_t slot) {
    auraCachedSource_t const previous = aura_cache_src[unit->s.number][slot];
    edict_t *source = g_edicts + previous.number;

    if (!source->inuse || source->serial != previous.serial || M_IsDead(source) || G_IsDeferredFree(source))
        return aura_cache_keys[slot].code == ID_DEVOTION_AURA ? AURA_KEEP_BUFF : AURA_DROP;
    bool const active = previous.ability.alias == ID_DEVOTION_AURA
        ? S_DevotionAuraSourceActive(source) : S_AuraUnitActive(source);
    if (!active || !S_SpellIsFriend(source, unit) || S_TimedAuraSourceOwns(source, previous.ability.alias))
        return AURA_DROP;
    FOR_LOOP(i, regen_source_count) {
        auraAbilityRef_t const ability = regen_sources[i].owned[aura_combat_owned_slots[slot]];
        if (regen_sources[i].source != source || !ability.alias) continue;
        abilityLevel_t const *row = G_AbilityLevel(ability.alias, ability.level);
        return previous.ability.alias == TIMED_JANGGO_ABILITY &&
               Vector2_distance(&source->s.origin2, &unit->s.origin2) > row->area + MAX(0.0f, unit->collision) &&
               aura_allows_target(source, unit, row->targs) ? AURA_KEEP_BUFF : AURA_DROP;
    }
    return AURA_KEEP_VALUE;
}

/* Ownership refreshes between the regular checks preserve the previous bonus without counting an extra miss. */
static void aura_cache_linger(edict_t *unit, float const *old, bool due, bool hard) {
    uint32_t const n = unit->s.number;
    FOR_LOOP(j, sizeof(aura_cache_keys) / sizeof(*aura_cache_keys)) {
        auraLoss_t const loss = aura_cache[n][j] || !old[j] || hard || aura_cache_keys[j].enemy
            ? AURA_DROP : aura_loss(unit, j);
        if (loss != AURA_DROP && (!due || ++aura_cache_misses[n][j] < 2)) {
            aura_cache[n][j] = old[j];
            continue;
        }
        if (loss == AURA_KEEP_BUFF) regen_visual_next_update[n] = 0;
        aura_cache_misses[n][j] = 0;
    }
}

static uint32_t aura_cache_slot(uint32_t code, uint32_t data) {
    FOR_LOOP(i, HERO_AURA_CACHE_KEYS)
        if (aura_cache_keys[i].code == code && aura_cache_keys[i].data == data) return i;
    return HERO_AURA_CACHE_KEYS;
}

static float hero_aura_bonus(edict_t *unit, uint32_t code, uint32_t data) {
    uint32_t const slot = aura_cache_slot(code, data);
    uint32_t ability_generation;

    if (slot == HERO_AURA_CACHE_KEYS || !unit || unit->s.number >= MAX_ENTITIES)
        return 0.0f;
    if (code == ID_BRILLIANCE && unit->mana.max_value <= 0.0f) return 0.0f;
    /* Slow auras are position-dependent and their range applies immediately,
     * so share the provider snapshot but evaluate current range and target
     * eligibility instead of caching the recipient result. */
    if (aura_cache_keys[slot].enemy) {
        float result = 0.0f;
        uint32_t const owned = aura_combat_owned_slots[slot];
        if (!S_AuraUnitActive(unit) || (aura_removed[unit->s.number] & (1u << owned))) return 0.0f;
        regen_aura_cache_update();
        FOR_LOOP(i, regen_source_count) {
            auraProvider_t const *source = regen_sources + i;
            auraAbilityRef_t const ability = source->owned[owned];
            edict_t *aura = source->source;
            abilityLevel_t const *row;
            if (!ability.alias || !S_AuraUnitActive(aura) || !S_SpellIsAliveTarget(aura)) continue;
            row = G_AbilityLevel(ability.alias, ability.level);
            if (!S_AuraReaches(aura, unit, row, true)) continue;
            /* Retail Aasl (Tornado Slow Aura) stores negative DataA1 (-0.60); take magnitude. */
            float const raw_val = row->data[data - 1].number + aura_upgrade_bonus(aura, ability.alias, data);
            result = MAX(result, fabsf(raw_val));
        }
        return result;
    }
    bool const active = S_AuraUnitActive(unit);
    bool const potion_hidden = !active && hero_aura_recipient_active(unit, ID_BRILLIANCE);
    if (!active && !potion_hidden) {
        aura_cache_hard[unit->s.number] = true;
        return 0.0f;
    }
    if (potion_hidden != aura_cache_potion_hidden[unit->s.number]) {
        aura_cache_potion_hidden[unit->s.number] = potion_hidden;
        aura_cache_hard[unit->s.number] = true;
    }
    if (potion_hidden && code != ID_BRILLIANCE) return 0.0f;
    ability_generation = G_AbilityDataGeneration();
    aura_cache_update_time();
    regen_aura_cache_update();
    bool source_changed = false;
    FOR_LOOP(i, regen_source_count) {
        auraProvider_t *source = regen_sources + i;
        bool const active = S_AuraUnitActive(source->source);
        if (active != source->active) {
            source->active = active;
            source_changed = true;
        }
    }
    if (aura_cache_generation[unit->s.number] != ability_generation || aura_cache_serial[unit->s.number] != unit->serial)
        aura_cache_hard[unit->s.number] = true;
    if (level.time >= aura_cache_next_update[unit->s.number] || aura_cache_hard[unit->s.number] || source_changed ||
        aura_cache_owner_seen[unit->s.number] != aura_cache_owner_generation) {
        bool const due = level.time >= aura_cache_next_update[unit->s.number];
        bool const hard = aura_cache_hard[unit->s.number];
        /* Buffs a script took off come back now. The art keeps its own 2 s deadline, which can fall just before this
         * check: a hurt unit, whose regeneration asks here every frame, waited for the one after. */
        if ((due || hard) && aura_removed[unit->s.number])
            aura_removed[unit->s.number] = 0, regen_visual_next_update[unit->s.number] = 0;
        float old[sizeof(aura_cache_keys) / sizeof(*aura_cache_keys)];
        memcpy(old, aura_cache[unit->s.number], sizeof(old));
        memset(aura_cache[unit->s.number], 0, sizeof(aura_cache[unit->s.number]));
        regen_aura_cache_update();
        FOR_LOOP(i, regen_source_count) {
            auraProvider_t const *source = regen_sources + i;
            edict_t *aura = source->source;
            bool const active_source = S_AuraUnitActive(aura);
            bool const hidden_devotion = !active_source && source->owned[AURA_OWNED_DEVOTION].alias == ID_DEVOTION_AURA &&
                                         S_DevotionAuraSourceActive(aura);
            if (!active_source && !hidden_devotion) continue;
            FOR_LOOP(j, sizeof(aura_cache_keys) / sizeof(*aura_cache_keys)) {
                auraAbilityRef_t const ability = source->owned[aura_combat_owned_slots[j]];
                abilityLevel_t const *row;
                if (aura_removed[unit->s.number] & (1u << aura_combat_owned_slots[j])) continue;
                if (!ability.alias) continue;
                if (hidden_devotion && ability.alias != ID_DEVOTION_AURA) continue;
                if (S_TimedAuraSourceOwns(aura, ability.alias)) continue;
                if (potion_hidden && aura_cache_keys[j].code != ID_BRILLIANCE) continue;
                if (aura_cache_keys[j].code == ID_BRILLIANCE && unit->mana.max_value <= 0.0f) continue;
                row = G_AbilityLevel(ability.alias, ability.level);
                if (!S_AuraReaches(aura, unit, row, aura_cache_keys[j].enemy) ||
                    !S_AuraAttackAllows(unit, aura_cache_keys[j].code, row)) continue;
                {
                    uint32_t const field = aura_cache_keys[j].data;
                    float amount = row->data[field - 1].number + aura_upgrade_bonus(aura, ability.alias, field);
                    /* ABILITY_BLF_PERCENT_BONUS_UAU3: when enabled, Unholy
                     * Aura's DataB is max-life regeneration per second. DataA
                     * remains the ordinary movement-speed fraction. */
                    if (aura_cache_keys[j].code == ID_UNHOLY_AURA &&
                        aura_cache_keys[j].data == 2 && row->data[2].number != 0.0f)
                        amount *= unit->health.max_value;
                    if (aura_cache_keys[j].code == ID_DEVOTION_AURA &&
                        aura_cache_keys[j].data == 1 && row->data[1].number != 0.0f) {
                        UnitBalance_t const *balance = unit->data.UnitBalance;
                        if (!balance) balance = G_UnitBalance(unit->class_id);
                        /* Had2 percent mode uses the authored `def` Defense Base,
                         * not realdef, agility, upgrades, or current runtime armor. */
                        amount *= balance ? (float)balance->baseArmor : 0.0f;
                    }
                    if (amount > aura_cache[unit->s.number][j]) {
                        aura_cache[unit->s.number][j] = amount;
                        aura_cache_src[unit->s.number][j] = MAKE(auraCachedSource_t,
                            .ability = ability, .serial = aura->serial, .number = aura->s.number);
                    }
                }
            }
        }
        aura_cache_linger(unit, old, due, hard);
        if (due || hard) aura_cache_next_update[unit->s.number] = level.time + AURA_UPDATE_MS;
        aura_cache_hard[unit->s.number] = false;
        aura_cache_owner_seen[unit->s.number] = aura_cache_owner_generation;
        aura_cache_generation[unit->s.number] = ability_generation;
        aura_cache_serial[unit->s.number] = unit->serial;
    }
    return aura_cache[unit->s.number][slot];
}

float S_HeroAuraBonus(edict_t *unit, uint32_t code) { return hero_aura_bonus(unit, code, 1); }

void S_RefreshAuraValues(edict_t *unit) {
    hero_aura_bonus(unit, unit->mana.max_value > 0.0f ? ID_BRILLIANCE : ID_DEVOTION_AURA, 1);
}

bool S_AuraRecipientActive(edict_t const *unit, uint32_t base_code) { return hero_aura_recipient_active(unit, base_code); }

bool S_AuraRemoved(edict_t const *unit, auraOwnedSlot_t slot) { return aura_removed[unit->s.number] & (1u << slot); }

/* A family whose last source is out of reach or dead while its buff stays: the aura that gave it. */
bool S_AuraLingers(edict_t *unit, auraOwnedSlot_t slot, auraAbilityRef_t *last) {
    uint32_t const key = aura_cache_slot(aura_owned_codes[slot], 1);
    if (key == HERO_AURA_CACHE_KEYS || aura_cache_keys[key].enemy || aura_cache[unit->s.number][key] == 0.0f ||
        aura_loss(unit, key) != AURA_KEEP_BUFF) return false;
    *last = aura_cache_src[unit->s.number][key].ability;
    return true;
}

/* What a script took off a unit: nothing of these families until the recipient's next regular check. */
void S_RemoveAuraValues(edict_t *unit, uint32_t slots) {
    uint32_t const n = unit->s.number;
    FOR_LOOP(i, HERO_AURA_CACHE_KEYS) {
        if (!(slots & (1u << aura_combat_owned_slots[i]))) continue;
        aura_cache[n][i] = 0;
        aura_cache_misses[n][i] = 0;
    }
    aura_removed[n] |= slots;
    if (slots & (1u << AURA_OWNED_LIFE_BLIGHT))
        memset(regen_value_cache[n][REGEN_FAMILY_LIFE_BLIGHT], 0, sizeof(regen_value_cache[n][REGEN_FAMILY_LIFE_BLIGHT]));
}

static uint32_t hero_timed_aura_base(timedAuraFamily_t family) {
    return family == TIMED_AURA_DEVOTION ? ID_DEVOTION_AURA : ID_ENDURANCE_AURA;
}

static float hero_timed_aura_bonus(edict_t *unit, timedAuraFamily_t family, uint32_t data) {
    timedAuraEffect_t const *effect = S_TimedAuraEffect(unit, family);
    float const legacy = hero_aura_bonus(unit, hero_timed_aura_base(family), data);
    return effect ? MAX(legacy, effect->value[data - 1]) : legacy;
}

float S_BrillianceManaRegen(edict_t *unit) { return hero_aura_bonus(unit, ID_BRILLIANCE, 1); }
float S_DevotionArmorBonus(edict_t *unit) { return hero_timed_aura_bonus(unit, TIMED_AURA_DEVOTION, 1); }
float S_UnholyHealthRegen(edict_t *unit) { return hero_aura_bonus(unit, ID_UNHOLY_AURA, 2); }
float S_UnholyMoveBonus(edict_t *unit) { return hero_aura_bonus(unit, ID_UNHOLY_AURA, 1); }
float S_EnduranceMoveBonus(edict_t *unit) { return hero_timed_aura_bonus(unit, TIMED_AURA_JANGGO, 1); }
float S_EnduranceAttackBonus(edict_t *unit) { return hero_timed_aura_bonus(unit, TIMED_AURA_JANGGO, 2); }
/* An attack aura's bonus while the unit still has the weapon its source's row names: the cached value is up to 2 s old. */
static float hero_aura_attack_bonus(edict_t *unit, uint32_t code) {
    float const bonus = hero_aura_bonus(unit, code, 1);
    if (bonus == 0.0f) return 0.0f;
    auraAbilityRef_t const ability = aura_cache_src[unit->s.number][aura_cache_slot(code, 1)].ability;
    return S_AuraAttackAllows(unit, code, G_AbilityLevel(ability.alias, ability.level)) ? bonus : 0.0f;
}

float S_VampiricLifeSteal(edict_t *unit) { return hero_aura_attack_bonus(unit, ID_VAMPIRIC_AURA); }

float S_SlowAuraMoveReduction(edict_t const *unit) {
    return MAX(0.0f, MIN(0.9f, hero_aura_bonus((edict_t *)unit, ID_SLOW_AURA, 1)));
}
float S_SlowAuraAttackReduction(edict_t const *unit) {
    return MAX(0.0f, MIN(0.9f, hero_aura_bonus((edict_t *)unit, ID_SLOW_AURA, 2)));
}
float S_CommandAuraAttackBonus(edict_t *unit) {
    return MAX(hero_aura_attack_bonus(unit, ID_COMMAND_AURA), hero_aura_attack_bonus(unit, ID_COMMAND_AURA_NEUTRAL));
}
float S_WarDrumsAttackBonus(edict_t *unit) { return hero_aura_attack_bonus(unit, ID_WAR_DRUMS); }
float S_TrueshotAttackBonus(edict_t *unit) { return hero_aura_attack_bonus(unit, ID_TRUESHOT_AURA); }

static bool attack_modifier_is_active(uint32_t code) {
    uint32_t const base = G_AbilityCode(code);
    return base == ID_SEARING_ARROWS || base == ID_DESTROYER_ORB || base == ID_POISON_ARROWS;
}

static uint32_t attack_modifier_code(edict_t *attacker, uint32_t *rank,
                                     heroabilitystatus_t **manual) {
    uint32_t code;
    if (!attacker || !attacker->unit_state) return 0;
    FOR_LOOP(i, MAX_UNIT_STATUSES) {
        heroabilitystatus_t *status = attacker->unit_state->statuses + i;
        if (!status->level || !(status->buff_flags & WC3_STATUS_BUFF_ONE_SHOT_ATTACK) ||
            (status->timestamp && status->timestamp <= G_Time())) continue;
        code = status->source_ability ? status->source_ability : status->code;
        if (!attack_modifier_is_active(code)) continue;
        *rank = status->rank ? status->rank : status->level;
        if (manual) *manual = status;
        return code;
    }
    code = attacker->unit_state->autocast;
    if (code && attack_modifier_is_active(code) && G_UnitAutocastIsOn(attacker, code)) {
        *rank = G_UnitAbilityLevel(attacker, code);
        return *rank ? code : 0;
    }
    return 0;
}

float S_SearingArrowDamage(edict_t *attacker, float damage) {
    uint32_t code, level = 0;
    heroabilitystatus_t *manual = NULL;
    if (!attacker || !attacker->unit_state ||
        (attacker->unit_state->attack1.weapon != WPN_MISSILE &&
         attacker->unit_state->attack1.weapon != WPN_MSPLASH)) return damage;
    code = attack_modifier_code(attacker, &level, &manual);
    /* Afak is committed at projectile launch, not again when a missile hits.
     * Launch snapshots its bonus and splash profile for every victim. */
    if (level && G_AbilityCode(code) == ID_DESTROYER_ORB) return damage;
    /* Poison Arrows is an autocast arrow like Searing Arrows, paid per shot; it was a status its button toggled,
     * which fired without mana and had no one-shot (issue #494). */
    if (!level) return damage;
    /* Autocast and a manually targeted one-shot use the same authored damage
     * and mana cost. With insufficient mana the weapon still fires normally. */
    if (attack_modifier_is_active(code)) {
        bool const paid = S_SpellSpendMana(attacker, code, level);
        if (manual) unit_removestatus(attacker, manual, STATUS_REMOVE_SCRIPT);
        if (!paid) return damage;
    }
    return damage + S_SpellData(code, level, 1);
}

/* Return the resolved Orb rank and its authored bonus only after the attack
 * projectile has been allocated. The caller snapshots all damage rings on the
 * missile; the next attack (or a later mana change) cannot change this shot. */
bool S_DestroyerOrbCommitAttack(edict_t *attacker, edict_t *target,
                                uint32_t *ability, uint32_t *rank, int *bonus) {
    heroabilitystatus_t *manual = NULL;
    uint32_t level = 0, code;
    bool paid;
    if (!attacker || !target || !ability || !rank || !bonus || !attacker->unit_state ||
        (attacker->unit_state->attack1.weapon != WPN_MISSILE &&
         attacker->unit_state->attack1.weapon != WPN_MSPLASH)) return false;
    code = attack_modifier_code(attacker, &level, &manual);
    if (!level || G_AbilityCode(code) != ID_DESTROYER_ORB) return false;
    /* Orb's magical enhancement cannot fire on an immune victim. The normal
     * weapon attack still proceeds without consuming mana. */
    paid = S_SpellIsEnemy(attacker, target) && S_SpellAllowsTarget(code, attacker, target) &&
           !S_UnitSpellImmune(target) && S_SpellSpendMana(attacker, code, level);
    if (manual) unit_removestatus(attacker, manual, STATUS_REMOVE_SCRIPT);
    if (!paid) return false;
    *ability = code;
    *rank = level;
    *bonus = (int)S_SpellData(code, level, 1);
    return true;
}

bool S_ColdArrowsIssueOrder(edict_t *attacker, edict_t *target, uint32_t ability) {
    return attacker && target && cold_attack_ability(ability) && G_UnitAbilityLevel(attacker, ability) &&
        S_AttackCanTarget(attacker, target) && attacker->unit_state &&
        attacker->unit_state->attack1.weapon == WPN_MISSILE && S_AttackArmOneShot(attacker, target, ability);
}

float S_ColdArrowsBonus(edict_t *attacker, edict_t *target, abilityAliasRef_t *breath) {
    uint32_t code = 0, level = 0;
    heroabilitystatus_t *manual = NULL;
    cstring_t buff_list, buff;

    if (!attacker || !target || !attacker->unit_state) return 0;
    weaponType_t const weapon = S_AttackWeapon(attacker, target)->weapon;
    if (weapon != WPN_MISSILE && weapon != WPN_MSPLASH && weapon != WPN_ARTILLERY) return 0;
    FOR_LOOP(i, MAX_UNIT_STATUSES) {
        heroabilitystatus_t *status = attacker->unit_state->statuses + i;
        uint32_t const source = status->source_ability ? status->source_ability : status->code;
        if (!status->level || (status->timestamp && status->timestamp <= G_Time()) ||
            !(status->buff_flags & WC3_STATUS_BUFF_ONE_SHOT_ATTACK) ||
            !cold_attack_ability(source)) continue;
        manual = status;
        code = source;
        level = status->rank ? status->rank : status->level;
        break;
    }
    /* TFT Frost Tower (Afra) and Frost Wyrm / Blue Dragon (Afrb) own passive
     * on-hit cold attacks with no selected autocast state. */
    if (!level) {
        uint32_t const frost_code = G_UnitAbilityLevel(attacker, ID_FROST_ATTACK) ? ID_FROST_ATTACK
            : (G_UnitAbilityLevel(attacker, MAKEFOURCC('A','f','r','b')) ? MAKEFOURCC('A','f','r','b') : 0);
        if (frost_code) {
            code = frost_code;
            level = G_UnitAbilityLevel(attacker, frost_code);
        }
    }
    if (!level && attacker->unit_state->autocast &&
        cold_attack_ability(attacker->unit_state->autocast) &&
        G_UnitAutocastIsOn(attacker, attacker->unit_state->autocast)) {
        code = attacker->unit_state->autocast;
        level = G_UnitAbilityLevel(attacker, code);
    }
    if (!code || !level) return 0;
    bool const passive_frost = G_AbilityCode(code) == ID_FROST_ATTACK || G_AbilityCode(code) == MAKEFOURCC('A','f','r','b');
    if (weapon == WPN_ARTILLERY && !passive_frost) return 0;
    if (!passive_frost) {
        if (S_UnitIsSilenced(attacker) || !S_SpellAllowsTarget(code, attacker, target)) {
            if (manual) unit_removestatus(attacker, manual, STATUS_REMOVE_SCRIPT);
            return 0;
        }
    }
    if (!S_SpellSpendMana(attacker, code, level)) {
        if (manual) unit_removestatus(attacker, manual, STATUS_REMOVE_SCRIPT);
        return 0;
    }
    if (manual) unit_removestatus(attacker, manual, STATUS_REMOVE_SCRIPT);
    /* The weapon decides which side of the damage event owns passive frost. Keep its alias and rank. */
    if (passive_frost) {
        *breath = MAKE(abilityAliasRef_t, .alias = code, .level = level);
        return S_SpellData(code, level, 1);
    }
    buff_list = S_SpellBuffId(code, level);
    /* Cold Arrows rows list their buffs by role:
     * non-stacking, stacking slow (Bcsd), stacking info. Stock 1.29.2 AHca and
     * ACcw author "BHca,Bcsd,Bcsi" and ANfa "BHca,Bcsd", so index 1 is the slow
     * Bcsd whose modifiers status_apply_authored_modifiers owns. */
    buff = S_SpellBuffToken(buff_list, 1);
    if (!buff) buff = "Bcsd";
    S_SpellApplyTimedTargetStatus(target, code, level, buff,
        S_SpellResistantDuration(code, level, target));
    return S_SpellData(code, level, 1);
}

bool S_FrostBreathHit(edict_t *attacker, edict_t *target, abilityAliasRef_t breath) {
    weaponType_t const weapon = S_AttackWeapon(attacker, target)->weapon;
    if (weapon == WPN_MISSILE && !S_DisableEvent(target, attacker)) return false;
    cstring_t buff = S_SpellBuffToken(S_SpellBuffId(breath.alias, breath.level), 0);
    if (!S_SpellApplyTimedTargetStatus(target, breath.alias, breath.level, buff ? buff : "Bfro",
                                       S_SpellResistantDuration(breath.alias, breath.level, target))) return true;
    return weapon != WPN_MSPLASH || S_DisableEvent(target, attacker);
}

/* Authored AbilityFunc MissileArt normally supplies this value. Keep the
 * stock Searing Arrow missile available for data sets that omit that field. */
cstring_t S_SearingArrowsMissileArt(edict_t *attacker) {
    uint32_t level = 0, code;
    cstring_t art;
    if (!attacker || !attacker->unit_state ||
        (attacker->unit_state->attack1.weapon != WPN_MISSILE &&
         attacker->unit_state->attack1.weapon != WPN_MSPLASH)) return NULL;
    code = attack_modifier_code(attacker, &level, NULL);
    /* Orb art is selected only after its mana is actually spent at launch. */
    if (level && G_AbilityCode(code) == ID_DESTROYER_ORB) return NULL;
    if (!code && attacker->unit_state->autocast && cold_attack_ability(attacker->unit_state->autocast) &&
        G_UnitAutocastIsOn(attacker, attacker->unit_state->autocast)) {
        code = attacker->unit_state->autocast;
        level = G_UnitAbilityLevel(attacker, code);
    }
    if (!code || !level || attacker->mana.value < S_SpellUnitCost(attacker, code, level))
        return NULL;
    art = G_AbilityEffectArt(code, WC3_EFFECT_MISSILE, 0);
    if (art) return art;
    return G_AbilityCode(code) == ID_DESTROYER_ORB ?
        "Abilities\\Spells\\Undead\\OrbOfDeath\\AnnihilationMissile.mdl" :
        "Abilities\\Weapons\\SearingArrow\\Missile.mdl";
}

static uint32_t mana_shield_buff(uint32_t code, uint32_t level) {
    cstring_t buff = S_SpellBuffId(code, level);
#if BZ_COMPAT_WORKAROUNDS
    /* RoC/TFT 1.07 omits ANms.BuffID; Mana Shield's stock active marker is BNms. */
    if ((!buff || strlen(buff) < 4) && G_AbilityCode(code) == ID_MANA_SHIELD) buff = "BNms";
#endif
    return buff && strlen(buff) >= 4 ? FS_SLKKey(buff) : 0;
}

static void mana_shield_remove(edict_t *unit, uint32_t buff) {
    FOR_LOOP(i, unit->unit_state ? MAX_UNIT_STATUSES : 0)
        if (unit->unit_state->statuses[i].level && unit->unit_state->statuses[i].code == buff)
            unit_removestatus(unit, unit->unit_state->statuses + i, STATUS_REMOVE_SCRIPT);
    G_InvalidateUnitInfoPanel(unit);
}

static void mana_shield_apply(edict_t *unit, uint32_t code, uint32_t level, uint32_t buff) {
    heroabilitystatus_t *status;
    if (!unit || !buff || unit->mana.value <= 0.0f) return;
    unit_addstatus(unit, GetClassName(buff), level);
    status = unit_findstatus(unit, buff);
    if (!status) return;
    status->source_ability = code;
    status->rank = level;
    status->buff_flags |= WC3_STATUS_BUFF_UNDISPELLABLE;
    unit_status_enabletargetart(unit, status, "origin");
}

/* Mana Shield owns its authored buff so learned-but-inactive abilities never intercept damage. */
BZ_ABILITY_PROC(CAbilityManaShield) {
    uint32_t code = call && call->item && call->item->code ? call->item->code : 0;
    auraAbilityRef_t ref;
    uint32_t level, buff;
    bool active;
    if (!code) {
        ref = mana_shield_ability(ent);
        code = ref.alias ? ref.alias : ID_MANA_SHIELD;
    }
    level = S_SpellLevel(ent, code); buff = mana_shield_buff(code, level);
    active = buff && G_UnitStatusLevel(ent, buff);
    switch (msg) {
    case A_TOGGLE_ON: return active;
    case A_COMMAND:
        /* Turning Mana Shield OFF costs 0 mana and is never blocked by cooldown (retail 1.29.2). */
        if (active) {
            if (M_IsDead(ent) || unit_hasstatusstate(ent, WC3_STATUS_STATE_STUNNED) ||
                S_UnitIsCycloned(ent) || S_UnitPolymorphed(ent) || S_UnitIsSilenced(ent)) return false;
            mana_shield_remove(ent, buff);
            return true;
        }
        return CAbilitySimpleSpell(ent, msg, call);
    case A_EXECUTE:
        if (active) mana_shield_remove(ent, buff);
        else mana_shield_apply(ent, code, level, buff);
        return true;
    case A_ORDER:
        if (!call || !call->order) return false;
        ref = mana_shield_ability(ent);
        if (!ref.alias) return false;
        code = ref.alias; level = ref.level; buff = mana_shield_buff(code, level);
        active = buff && G_UnitStatusLevel(ent, buff);
        if (!strcmp(call->order, "manashieldon")) {
            if (!active) mana_shield_apply(ent, code, level, buff);
            return true;
        }
        if (!strcmp(call->order, "manashieldoff")) {
            if (active) mana_shield_remove(ent, buff);
            return true;
        }
        return false;
    case A_DISABLE:
    case A_UNIT_REMOVE:
        if (active) mana_shield_remove(ent, buff);
        return true;
    default: return CAbilitySimpleSpell(ent, msg, call);
    }
}

/* Retail DataA is damage absorbed per mana and DataB is the fraction of each hit absorbed. */
float S_ManaShieldDamage(edict_t *target, float damage) {
    auraAbilityRef_t ref = mana_shield_ability(target);
    uint32_t code = ref.alias ? ref.alias : ID_MANA_SHIELD;
    uint32_t level = ref.level ? ref.level : G_UnitAbilityLevel(target, ID_MANA_SHIELD);
    uint32_t buff = level ? mana_shield_buff(code, level) : 0;
    float ratio, fraction, absorbed;
    if (!buff || !G_UnitStatusLevel(target, buff) || damage <= 0.0f || target->mana.value <= 0.0f) return damage;
    ratio = S_SpellData(code, level, 1);
    fraction = MIN(1.0f, MAX(0.0f, S_SpellData(code, level, 2)));
    if (ratio <= 0.0f || fraction <= 0.0f) return damage;
    absorbed = MIN(damage * fraction, target->mana.value * ratio);
    target->mana.value = MAX(0.0f, target->mana.value - absorbed / ratio);
    if (target->mana.value <= 0.0f) mana_shield_remove(target, buff);
    return damage - absorbed;
}

/* Called after the attack resolver has selected the active weapon profile.
 * Do not infer melee from Attack 1 when the hit used Attack 2. */
float S_ThornsMeleeDamageReturn(edict_t const *target, float damage) {
    return target && damage > 0.0f ? damage * hero_aura_bonus((edict_t *)target, ID_THORNS_AURA, 1) : 0.0f;
}

/* Melee is the engine's one definition: a ranged instant weapon (Rifleman) used to count and took the return. */
float S_ThornsDamageReturn(edict_t const *target, edict_t const *attacker, float damage) {
    if (!target || !attacker || !attacker->unit_state || !S_AttackProfileIsMelee(&attacker->unit_state->attack1))
        return 0.0f;
    return S_ThornsMeleeDamageReturn(target, damage);
}

bool S_EvasionRoll(edict_t *target) {
    abilityAliasRef_t ev;
    uint32_t level;
    float chance;
    /* Fix (#1712): a paused unit never evades. 1.29.2 (combat-procs.j): paused Demon Hunters with Evasion 3 took
     * 165 of 170 swings, the rest still in the air at the end; ours kept rolling for them and they took 112. */
    if (!target || S_UnitPolymorphed(target) || G_UnitHasFlag(target, UNIT_FLAG_PAUSED)) return false;
    ev = S_ResolveAbilityAlias(target, ID_EVASION);
    chance = ev.alias && ev.level ? S_SpellData(ev.alias, ev.level, 1) : 0.0f;
    if (G_InventoryCanUseItems(target)) {
        FOR_LOOP(slot, G_InventoryCapacity(target)) {
            edict_t *item = G_InventoryItem(target, slot);
            cstring_t abilities = item ? G_ItemAbilityList(item) : NULL;
            if (!abilities) continue;
            PARSE_LIST(abilities, name, parse_segment) {
                uint32_t const code = strlen(name) == 4 ? FS_SLKKey(name) : 0;
                float item_chance;
                if (!code || G_AbilityCode(code) != ID_EVASION) continue;
                item_chance = S_SpellData(code, 1, 1);
                chance = MAX(chance, item_chance);
            }
        }
    }
    /* Retail 1.29.2: Evasion sources do not stack; highest single evasion chance wins. */
    level = G_UnitAbilityLevel(target, ID_DRUNKEN_BRAWLER);
    { uint32_t code = ID_DRUNKEN_BRAWLER;
      if (!level) { code = ID_DRUNKEN_BRAWLER_CAMPAIGN; level = G_UnitAbilityLevel(target, code); }
      if (level) chance = MAX(chance, S_SpellData(code, level, 4)); }
    return chance > 0.0f && (float)(G_Rand() % 10000) / 10000.0f < chance;
}

float S_CriticalStrikeMultiplier(edict_t *attacker, float damage) {
    /* Resolve the owned alias/rank, not only the inherited parent: creep and
     * campaign variants can author distinct chance and damage multipliers. */
    static uint32_t const bases[] = {
        ID_CRITICAL_STRIKE, ID_CREEP_CRITICAL_STRIKE,
        ID_DRUNKEN_BRAWLER, ID_DRUNKEN_BRAWLER_CAMPAIGN
    };
    if (!attacker || S_UnitPolymorphed(attacker)) return 1.0f;
    FOR_LOOP(i, sizeof(bases) / sizeof(bases[0])) {
        abilityAliasRef_t const own = S_ResolveAbilityAlias(attacker, bases[i]);
        if (!own.level) continue;
        if ((float)(G_Rand() % 100) >= S_SpellData(own.alias, own.level, 1)) return 1.0f;
        {
            float const multiplier = MAX(1.0f, S_SpellData(own.alias, own.level, 2));
            float const crit = damage * multiplier;
            char text[24];
            snprintf(text, sizeof(text), "%d!", (int)crit);
            G_CombatFloatingText(attacker, "CriticalStrike", text);
            return multiplier;
        }
    }
    return 1.0f;
}

float S_CriticalStrikeDamage(edict_t *attacker, float damage) {
    return damage * S_CriticalStrikeMultiplier(attacker, damage);
}

float S_SpikedArmorBonus(edict_t const *unit) {
    uint32_t level = G_UnitAbilityLevel(unit, ID_SPIKED_CARAPACE);
    return level ? S_SpellData(ID_SPIKED_CARAPACE, level, 3) : 0.0f;
}

float S_SpikedCarapaceDamageReturn(edict_t const *unit, float damage) {
    abilityAliasRef_t const own = S_ResolveAbilityAlias((edict_t *)unit, ID_SPIKED_CARAPACE);
    if (!own.level || damage <= 0.0f || S_UnitPolymorphed(unit)) return 0.0f;
    return damage * S_SpellData(own.alias, own.level, 1);
}

float S_SpikedBarricadesDamageReturn(edict_t const *unit, float damage) {
    int32_t const tech_level = G_SpikedBarricadesResearchLevel(unit);

    if (damage <= 0.0f) return 0.0f;
    if (tech_level >= 0) {
        UpgradeData_t const *upgrade;
        float base = 4.0f, increment = 6.0f;
        if (!tech_level) return 0.0f;
        if (G_SpikedBarricadesModernEnabled())
            return 5.0f + damage * (tech_level >= 2 ? 0.50f : 0.20f);
        /* In classic data the upgrade's base/mod fields are the flat damage
         * and improvement. Respect custom UpgradeData whenever supplied. */
        upgrade = G_UpgradeData(MAKEFOURCC('R', 'o', 's', 'p'));
        if (upgrade && upgrade->id == MAKEFOURCC('R', 'o', 's', 'p')) {
            FOR_LOOP(i, 4) {
                /* Percentage-based modern UpgradeData values must not leak
                 * into the disabled-by-default classic calculation. Classic
                 * damage values use positive flat base and flat increment. */
                if (upgrade->effect[i] && upgrade->effectBase[i] >= 1.0f &&
                    upgrade->effectMod[i] >= 1.0f) {
                    base = upgrade->effectBase[i];
                    increment = upgrade->effectMod[i];
                    break;
                }
            }
        }
        return MAX(0.0f, base + increment * (float)(tech_level - 1));
    }
    /* Custom standalone Aspi, without Rosp in Upgrades Used. */
    {
        abilityAliasRef_t const own = S_ResolveAbilityAlias((edict_t *)unit, ID_SPIKED_BARRICADES);
        if (!own.level) return 0.0f;
        return MAX(S_SpellData(own.alias, own.level, 2), damage * S_SpellData(own.alias, own.level, 1));
    }
}

/* Keep the old combined query for existing callers, while combat emits two
 * independent retaliation events with their own damage semantics. */
float S_SpikedDamageReturn(edict_t const *unit, float damage) {
    return S_SpikedCarapaceDamageReturn(unit, damage) +
           S_SpikedBarricadesDamageReturn(unit, damage);
}

/* Pulverize is a passive attack proc. DataA is percent chance, DataB damage,
 * DataC/D full/half damage radii; the authored Area cell is unused.
 * Its damage is an authored physical-spell event, so secondary victims do not
 * recursively trigger attack listeners. */
void S_PulverizeAttack(edict_t *attacker, edict_t const *primary) {
    abilityAliasRef_t ability = S_ResolveAbilityAlias(attacker, ID_PULVERIZE);
    uint32_t code = ability.alias, level = ability.level;
    float full_radius, partial_radius, chance, full_damage, partial_damage;
    if (!level || !primary) return;
    chance = S_SpellData(code, level, 1) * 0.01f;
    if ((float)(G_Rand() % 10000) / 10000.0f >= chance) return;
    full_damage = S_SpellData(code, level, 2);
    partial_damage = full_damage * 0.5f;
    full_radius = S_SpellData(code, level, 3);
    partial_radius = S_SpellData(code, level, 4);
    FILTER_EDICTS(target, target != attacker && target != primary &&
                  S_SpellAreaReaches(target) && S_SpellIsEnemy(attacker, target) &&
                  G_UnitTargetType(target) == TARG_GROUND) {
        float distance = Vector2_distance(&target->s.origin2, &primary->s.origin2);
        float amount = distance <= full_radius ? full_damage :
                       distance <= partial_radius ? partial_damage : 0.0f;
        if (amount > 0.0f) S_SpellDamage(target, attacker, (int)amount);
    }
}
