#include "s_skills.h"
#include "s_hit_clock.h"

#define ID_CHAIN_LIGHTNING_VISIT MAKEFOURCC('C', 'L', 'v', 's')
#define CHAIN_LIGHTNING_BOLT_MS 1000 // ms a bolt lasts in 1.29.2 (#3165), fading from its first tick on; it was 2000
#define CHAIN_LIGHTNING_JUMP_MS 250 // ms from EFFECT to first strike and between strikes in 1.29.2 (#1791)

/* A null target asks whether any strike has landed. The main
 * thinker owns the next damage/radius/jump count, while small no-client marker
 * edicts remember target identity (pointer + spawn generation) so simultaneous
 * or delayed jumps cannot revisit an earlier unit. */
static bool chain_lightning_visited(edict_t *thinker, edict_t const *target) {
    FILTER_EDICTS(marker, marker->class_id == ID_CHAIN_LIGHTNING_VISIT &&
                  S_SpellChannelOwner(marker) == thinker &&
                  (!target || (marker->goalentity == target && marker->resources == target->spawn_time)))
        return true;
    return false;
}

static bool chain_lightning_mark_visited(edict_t *thinker, edict_t *target) {
    edict_t *marker = G_Spawn();
    if (!marker) return false;
    marker->class_id = ID_CHAIN_LIGHTNING_VISIT;
    marker->svflags |= SVF_NOCLIENT;
    marker->owner = thinker;
    G_AddChannel(marker);
    G_GetChannel(marker)->owner_spawn_time = thinker->spawn_time;
    marker->goalentity = target;
    marker->resources = target->spawn_time;
    return true;
}

static void chain_lightning_finish(edict_t *thinker) {
    edict_t *markers[32];
    uint32_t count = 0;
    FILTER_EDICTS(marker, marker->class_id == ID_CHAIN_LIGHTNING_VISIT &&
                  S_SpellChannelOwner(marker) == thinker)
        if (count < 32) markers[count++] = marker;
    FOR_LOOP(i, count) G_FreeEdict(markers[i]);
    G_FreeEdict(thinker);
}

/* Pick the nearest unvisited enemy only once the ordered target has been hit. */
static edict_t *chain_lightning_next(edict_t *thinker, edict_t *caster) {
    edict_t *next = NULL;
    float nearest_distance = 0.0f;

    FILTER_EDICTS(target, S_SpellBounceTargetAllowed(caster, thinker->class_id, thinker, target,
                                                    thinker->collision, false)) {
        float distance;
        if (chain_lightning_visited(thinker, target)) continue;
        distance = Vector2_distance(&target->s.origin2, &thinker->s.origin2);
        /* Warcraft Chain Lightning follows the nearest eligible unvisited unit.
         * FILTER_EDICTS' stable scan order is the deterministic tie breaker. */
        if (!next || distance < nearest_distance) {
            next = target;
            nearest_distance = distance;
        }
    }
    return next;
}

static void chain_lightning_bolt(edict_t *thinker, edict_t *next) {
    if (thinker->goalentity && thinker->goalentity->inuse && thinker->goalentity->spawn_time == thinker->damage) {
        G_SpawnAbilityLightning(&(abilityLightningParams_t){
            .ability_id = thinker->class_id, .index = 1,
            .source = thinker->goalentity, .target = next, .linked = true,
            .duration_ms = CHAIN_LIGHTNING_BOLT_MS, .fade_ms = LIGHTNING_FADE_MS,
        });
    } else {
        vec3_t from = { thinker->s.origin2.x, thinker->s.origin2.y,
            CM_GetHeightAtPoint(thinker->s.origin2.x, thinker->s.origin2.y) + G_UnitImpactZ(next->class_id) };
        vec3_t to = G_UnitImpactPoint(next);
        uint32_t lightning = G_AbilityLightningId(thinker->class_id, 1);
        if (lightning) G_LightningAdd(&(lightningAddParams_t){
            .effect_id = lightning, .source = &from, .target = &to,
            .color = COLOR32_WHITE, .duration_ms = CHAIN_LIGHTNING_BOLT_MS, .fade_ms = LIGHTNING_FADE_MS,
        });
    }
}

/* #1791: EFFECT launches the first bolt. The ordered unit takes damage one
 * interval later, before any nearest-target search. */
void chain_lightning_think(edict_t *thinker) {
    edict_t *caster, *next;
    if (!thinker || !thinker->inuse) return;
    caster = S_SpellChannelOwner(thinker);
    if (!caster || !thinker->resources) {
        chain_lightning_finish(thinker);
        return;
    }
    if (G_Time() < thinker->freetime) return;
    if (chain_lightning_visited(thinker, NULL)) {
        next = chain_lightning_next(thinker, caster);
        if (next) chain_lightning_bolt(thinker, next);
    } else {
        next = thinker->goalentity;
        if (!S_SpellIsAliveTarget(next) || next->spawn_time != thinker->damage) next = NULL;
    }
    if (!next) {
        chain_lightning_finish(thinker);
        return;
    }
    S_SpellDamage(next, caster, (int)MAX(1.0f, thinker->wait));
    G_SpawnAbilityEffectTarget(thinker->class_id, WC3_EFFECT_TARGET, 0, next, NULL, true);
    if (!--thinker->resources || !chain_lightning_mark_visited(thinker, next)) {
        chain_lightning_finish(thinker);
        return;
    }
    thinker->goalentity = next;
    thinker->damage = next->spawn_time;
    thinker->s.origin2 = next->s.origin2;
    thinker->wait *= thinker->velocity;
    /* A frame may cross a deadline by 50 ms. Keep that lateness out of the next interval. */
    thinker->freetime += CHAIN_LIGHTNING_JUMP_MS;
}

BZ_SIMPLE_SPELL_PROC(AbilityChainLightning) {
    uint32_t level = S_SpellLevel(caster, spell->code);
    uint32_t hits = MIN(32, (uint32_t)MAX(0.0f, S_SpellData(spell->code, level, 2)));
    float damage = S_SpellData(spell->code, level, 1);
    edict_t *thinker;

    if (!st.entity || !hits) return;
    G_PlayAbilityEffectSound(spell->code, &st.entity->s.origin2);
    G_SpawnAbilityLightning(&(abilityLightningParams_t){
        .ability_id = spell->code, .source = caster, .target = st.entity,
        .duration_ms = CHAIN_LIGHTNING_BOLT_MS, .fade_ms = LIGHTNING_FADE_MS,
    });

    thinker = G_Spawn();
    if (!thinker) return;
    thinker->class_id = spell->code;
    thinker->svflags |= SVF_NOCLIENT;
    thinker->owner = caster;
    G_AddChannel(thinker);
    G_GetChannel(thinker)->owner_spawn_time = caster->spawn_time;
    thinker->s.origin2 = st.entity->s.origin2;
    thinker->goalentity = st.entity;
    thinker->damage = st.entity->spawn_time;
    thinker->collision = S_SpellNumber(spell->code, ABILITY_NUMBER_AREA, level);
    thinker->wait = damage;
    thinker->velocity = 1.0f - S_SpellData(spell->code, level, 3);
    thinker->resources = hits;
    /* EFFECT can land inside a frame. Rounding it up delayed every subsequent strike (#1791). */
    thinker->freetime = S_CastTime() + CHAIN_LIGHTNING_JUMP_MS;
    thinker->think = chain_lightning_think;
}
