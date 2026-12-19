#include "g_local.h"
#include "region_walk.h"
#include "jass/jass.h"

/* Units that come into play and the region-enter events they raise (#3045, trigger-events.md#region-enter-of-a-new-unit).
 *
 * 1.29.2 evaluates the enter filters of every newly made unit on the spot, before the event that tells of it (summoned,
 * trained, hired, construction started), and runs the enter actions after the other triggers of the moment. A unit that
 * only comes back (raised, revived, unloaded, shown) enters nothing unless it comes back in another region.
 *
 * SP_SpawnAtLocation marks each new unit ARRIVAL_ENTER. Whoever tells of it calls G_UnitEnteredWorld first;
 * G_RunEntities does it for the rest, in the frame the unit was made. */

/* gameEvent_t.value of a new unit's enter event until events_drain has moved it behind the other queued events. */
#define ENTER_ARRIVED 1

/* Retail CreateUnit evaluates matching EVENT_GAME_ENTER_REGION filters before returning so UnitIndexer-style
 * scripts set GetUnitUserData(u) immediately, and queues the triggers that pass. Setting old_origin here
 * prevents G_RunEntities from replaying the crossing. */
void G_UnitEnteredWorldNow(edict_t *ent) {
    uint32_t registry_high_water, spawn_time;
    if (!ent || !ent->inuse || !(ent->svflags & SVF_MONSTER)) return;
    ent->old_origin = ent->s.origin2;
    ent->arrival = ARRIVAL_RANGE;
    if (!level.vm) return;
    registry_high_water = G_EventRegistryHighWater();
    spawn_time = ent->spawn_time;
    for (uint32_t word = 0; word < (registry_high_water + 63) / 64; ++word) {
        uint64_t touch_events = level.events.touch_trigger_mask[word];
        while (touch_events) {
            uint32_t const event_index = word * 64 + (uint32_t)__builtin_ctzll(touch_events);
            event_t *evt = &level.events.handlers[event_index];
            handle_t event_handle, region_handle;
            region_t *region;
            touch_events &= touch_events - 1;
            if (!evt->inuse || evt->type != EVENT_GAME_ENTER_REGION) continue;
            event_handle = G_EventHandle(evt);
            region_handle = evt->region;
            region = G_RegionFromHandle(evt->region);
            if (region && G_RegionContains(region, &ent->s.origin2) &&
                jass_evaluateeventfilter(level.vm, evt->filter, ent) &&
                ent->inuse && ent->spawn_time == spawn_time && !G_IsDeferredFree(ent) &&
                G_EventFromHandle(event_handle) == evt && evt->region == region_handle)
            {
                /* Only the filter runs inside CreateUnit; 1.29.2 runs the trigger's condition and actions on the
                 * event pass after the script (#1275, probe create-unit-enter.j). They ran here before. */
                gameEvent_t *queued = G_PublishEventWithValue(ent, EVENT_GAME_ENTER_REGION, NULL, ENTER_ARRIVED);
                if (queued) queued->responseTo = evt;
            }
            if (!ent->inuse || ent->spawn_time != spawn_time || G_IsDeferredFree(ent)) return;
        }
    }
}

/* Reports a new unit once, from the place that tells of it. A unit that was in play already (a raised corpse, which
 * raises the summon event too) carries no mark and enters nothing. */
void G_UnitEnteredWorld(edict_t *ent) {
    if (ent && ent->arrival == ARRIVAL_ENTER) G_UnitEnteredWorldNow(ent);
}

/* A move made outside the entity pass: evaluate its crossings, then make the new place the next baseline. */
void G_UnitCrossed(edict_t *ent, vec2_t const *old_position) {
    ent->old_origin = *old_position;
    G_TouchTriggers(ent, NULL);
    ent->old_origin = ent->s.origin2;
}

/* The start of an entity pass: a unit that entered since the last one gets its range check in this one. */
unitArrival_t G_NextArrival(unitArrival_t arrival) {
    return arrival == ARRIVAL_RANGE ? ARRIVAL_RANGE_CHECK : arrival == ARRIVAL_RANGE_CHECK ? ARRIVAL_NONE : arrival;
}

static bool range_in_sight(edict_t const *ent) {
    return !(ent->svflags & SVF_DEADMONSTER) && !(ent->s.renderfx & RF_HIDDEN);
}

/* Whether this pass brought two units within `range` of each other, by a move or because one of them is new. 1.29.2
 * looks at intervals and takes whoever stands there for the first time, a unit made inside the range included
 * (enter-in-range.j). CreateUnit's never counted here; a summon counted by its way from the map centre. */
bool G_InRangeEntered(edict_t const *a, edict_t const *b, float range) {
    if (Vector2_distance(&a->s.origin2, &b->s.origin2) > range) return false;
    if (a->arrival == ARRIVAL_RANGE_CHECK || b->arrival == ARRIVAL_RANGE_CHECK)
        return range_in_sight(a) && range_in_sight(b);
    return Vector2_distance(&a->old_origin, &b->old_origin) > range;
}

static bool enter_is_arrival(gameEvent_t const *evt) {
    return evt->type == EVENT_GAME_ENTER_REGION && evt->value == ENTER_ARRIVED && evt->responseTo;
}

/* The event pass reached a new unit's enter event. Moves it and every other one in the queue behind the rest, one
 * registration after the other: 1.29.2 runs the summon or train-finish trigger first, and eight summoned skeletons ran
 * one region's actions eight times before the next region's (enter-ways.j). The slots they leave stay, without a
 * registration, so that no event moves to an ordinal a later trigger would not hear (event_t.since). False when the
 * event can run where it is. */
bool G_ArrivalsLast(gameEvent_t *reached) {
    uint32_t const first = level.events.read, end = level.events.write;
    uint32_t count = 0;
    if (!enter_is_arrival(reached)) return false;
    reached->value = 0;
    if (first == end) return false;
    walkEnter_t *entries = gi.MemAlloc((end - first + 1) * sizeof(*entries));
    if (!entries) {
        fprintf(stderr, "Region enter: out of memory ordering a new unit's events, its trigger runs before later ones\n");
        return false;
    }
    entries[count] = (walkEnter_t){ .event = *reached, .ordinal = count }, count++;
    for (uint32_t i = first; i < end; i++) {
        gameEvent_t *evt = G_QueuedEvent(i);
        if (!enter_is_arrival(evt)) continue;
        evt->value = 0;
        entries[count] = (walkEnter_t){ .event = *evt, .ordinal = count }, count++;
        evt->responseTo = NULL;
    }
    qsort(entries, count, sizeof(*entries), G_CompareEnters);
    FOR_LOOP(i, count) {
        gameEvent_t *queued = G_PublishEvent(NULL, EVENT_GAME_ENTER_REGION);
        if (queued) *queued = entries[i].event;
    }
    gi.MemFree(entries);
    return true;
}

void G_PublishSummonEvents(edict_t *summoner, edict_t *summoned) {
    if (!summoner || !summoned) return;
    if (WC3_MISHA_DEBUG_ENABLED() && summoner->class_id == MAKEFOURCC('O','r','e','x'))
        fprintf(stderr, "WC3_MISHA publish-summon caster=%u id=%.4s summoned=%u id=%.4s owner=%u ability=%.4s\n",
                (unsigned)summoner->s.number, (cstring_t)&summoner->class_id,
                (unsigned)summoned->s.number, (cstring_t)&summoned->class_id,
                (unsigned)summoned->s.player,
                summoned->summon_ability ? (cstring_t)&summoned->summon_ability : "----");
    G_UnitEnteredWorld(summoned);
    G_PublishEventWithSource(summoner, EVENT_PLAYER_UNIT_SUMMON, summoned);
    G_PublishEventWithSource(summoner, EVENT_UNIT_SUMMON, summoned);
}
