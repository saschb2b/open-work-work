#include "script/effect_handle.h"
#include "script/handle_ids.h"

bool G_EffectHandleIndex(handle_t value, uint32_t *id) {
    uintptr_t const offset = (uintptr_t)value - (uintptr_t)level.effects;
    if (offset >= level.num_effects * sizeof(scriptEffect_t) || offset % sizeof(scriptEffect_t)) return false;
    if (id) *id = offset / sizeof(scriptEffect_t);
    return true;
}

edict_t *G_EffectArt(scriptEffect_t const *handle) {
    if (!handle || handle->entity >= globals.num_edicts) return NULL;
    edict_t *art = &g_edicts[handle->entity];
    return art->inuse && art->serial == handle->serial && G_UnitHasFlag(art, UNIT_FLAG_SPECIAL_EFFECT) ? art : NULL;
}

static uint32_t EffectTime(void) { return level.timer_at ? level.timer_at : G_Time(); }

/* The art of an effect on a unit may have gone with that unit. Destroying the effect still gives back its number. */
void G_DestroyScriptEffect(scriptEffect_t *handle) {
    edict_t *art = G_EffectArt(handle);
    if (!handle || handle->entity == UINT32_MAX) return;
    G_EndJassEffectNumber(handle->script_id);
    handle->entity = UINT32_MAX;
    handle->destroyed_at = EffectTime();
    handle->timer_order = level.last_timer_start_order;
    if (!art) return;
    handle->last = art->s.origin;
    /* M_MoveFrame truncates the step. Once detached, no script can unfreeze the final sequence. */
    if (FRAMETIME * art->animation_speed < 1.0f) art->animation_speed = 1.0f;
    G_DestroyEffect(art);
}

/* At five seconds the old clock still reads the pose. A timer started after destruction reads zero. */
static bool EffectRetained(scriptEffect_t const *handle) {
    if (handle->entity != UINT32_MAX) return false;
    uint32_t const age = EffectTime() - handle->destroyed_at;
    return age < 5000 || (age == 5000 && level.timer_order <= handle->timer_order);
}

vec3_t G_EffectPosition(scriptEffect_t const *handle) {
    edict_t const *art = G_EffectArt(handle);
    if (art) return art->s.origin;
    return handle && EffectRetained(handle) ? handle->last : (vec3_t){ 0 };
}

scriptEffect_t *G_NewEffectHandle(edict_t *art) {
    uint32_t i = 0;
    for (; i < level.num_effects; i++) {
        scriptEffect_t const *slot = &level.effects[i];
        if (!EffectRetained(slot) && !G_EffectArt(slot)) break;
    }
    if (i == MAX_ENTITIES) {
        fprintf(stderr, "JASS: all %u effect handles still active\n", (unsigned)MAX_ENTITIES);
        G_FreeEdict(art);
        return NULL;
    }
    if (i == level.num_effects) level.num_effects++;
    scriptEffect_t *slot = &level.effects[i];
    *slot = (scriptEffect_t){
        .entity = art - g_edicts, .serial = art->serial, .script_id = G_AllocJassObjectId(NULL),
        .creation = art->s.origin
    };
    return slot;
}
