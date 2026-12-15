#include "s_skills.h"

/* #1788: the zero is a notification, with no damage to mitigate. A trigger
 * can remove either participant or reuse its slot before the spell resumes. */
bool S_DisableEvent(edict_t *target, edict_t *caster) {
    uint32_t const source_serial = caster->serial, target_serial = target->serial;
    jassDamageEvent_t event = { .target = target, .source = caster, .damage_type = 14u /* DAMAGE_TYPE_MAGIC */ };
    (void)G_DispatchDamageEvent(&event, false, false);
    return caster->inuse && caster->serial == source_serial && !G_IsDeferredFree(caster) &&
           target->serial == target_serial && !G_IsDeferredFree(target) && S_SpellIsAliveTarget(target);
}

void S_DisableSource(heroabilitystatus_t *status, edict_t *caster, uint32_t ability) {
    if (!status) return;
    status->source = caster;
    status->source_spawn_time = caster->spawn_time;
    status->source_ability = ability;
}

edict_t *S_StatusExpirySource(heroabilitystatus_t const *status) {
    switch (status->source_ability) {
    case MAKEFOURCC('A','H','t','b'):
    case MAKEFOURCC('A','O','w','s'):
    case MAKEFOURCC('A','H','b','n'):
    case MAKEFOURCC('A','O','h','x'):
        return S_SpellStatusSource(status);
    case MAKEFOURCC('A','U','i','m'):
        return G_IsDeferredFree(status->source) ? NULL : S_SpellStatusSource(status);
    default:
        return NULL;
    }
}
