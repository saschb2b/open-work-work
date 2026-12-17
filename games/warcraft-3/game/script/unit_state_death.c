#include "g_local.h"
#include "unit_state_death.h"
#include "skills/s_skills.h"
#include "units/death_timing.h"

void G_RunJassUnitDeathEventsNow(edict_t *unit, uint32_t first_event) {
    /* A native's scripted unit death runs the player notification before the unit notification in 1.29.2.
     * The unit's death callback publishes its pair together, and may skip it for reincarnation. */
    for (uint32_t n = MAX(first_event, level.events.read); n + 1 < level.events.write; n++) {
        gameEvent_t *first = G_QueuedEvent(n), *second = G_QueuedEvent(n + 1);
        if (first->edict != unit || first->type != EVENT_UNIT_DEATH ||
            second->edict != unit || second->type != EVENT_PLAYER_UNIT_DEATH) continue;
        gameEvent_t const death = *first;
        *first = *second;
        *second = death;
        S_AttackScriptDeath(unit, n);
        break;
    }
    G_RunEventsNow();
}

void G_JassUnitStateDeath(edict_t *unit) {
    uint32_t const start = level.events.write;
    G_SetHealth(unit, 0.0f);
    unit->die(unit, NULL);
    if ((unit->s.flags & EF_FOW_BLOCKER) && M_IsDead(unit)) G_FowMarkBlockersDirty();
    G_RunJassUnitDeathEventsNow(unit, start);
}

void G_JassSetUnitLife(edict_t *unit, float value) {
    float const clamped = MIN(unit->health.max_value, value);
    if (!M_IsDead(unit) && clamped <= UNIT_MIN_LIFE && unit->die) G_JassUnitStateDeath(unit);
    else G_SetHealth(unit, clamped);
}
