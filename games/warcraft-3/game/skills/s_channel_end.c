#include "s_channel_end.h"

static bool channel_end_current(edict_t const *entity, uint32_t serial) {
    return entity && entity->inuse && entity->serial == serial && !G_IsDeferredFree(entity);
}

/* A nested order in the player listener completes before the unit listener
 * runs. Removal ends dispatch and prevents an outer order reaching a new unit. */
bool S_RunChannelEnd(channelEnd_t *cut) {
    static EVENTTYPE const scopes[] = { EVENT_PLAYER_UNIT_SPELL_ENDCAST, EVENT_UNIT_SPELL_ENDCAST };
    gameEvent_t *event = &cut->event;
    edict_t *caster = event->edict;
    if (!caster->inuse || caster->serial != cut->caster_serial) return false;
    FOR_LOOP(i, sizeof(scopes) / sizeof(*scopes)) {
        if (G_IsDeferredFree(caster)) break;
        if (!channel_end_current(event->source, cut->target_serial)) event->source = NULL;
        event->type = scopes[i];
        G_RunChannelEndScope(event);
        if (!caster->inuse || caster->serial != cut->caster_serial) return false;
    }
    return true;
}
