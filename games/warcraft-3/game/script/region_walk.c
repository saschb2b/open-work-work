#include "g_local.h"
#include "region_walk.h"

typedef struct {
    gameEvent_t event;
    uint32_t ordinal;
} walkEnter_t;

/* Use the touch mask's registration order, preserving filter visits within each registration. */
static int walk_enter_compare(void const *a, void const *b) {
    walkEnter_t const *left = a, *right = b;
    event_t const *l = left->event.responseTo, *r = right->event.responseTo;
    if (l != r) return l < r ? -1 : 1;
    return (left->ordinal > right->ordinal) - (left->ordinal < right->ordinal);
}

void G_FinishWalkEnters(regionWalk_t *walk) {
    if (!walk->unordered) return;
    uint32_t const first = MAX(walk->first, level.events.read);
    if (first >= walk->end) return;
    uint32_t const count = walk->end - first;
    walkEnter_t *entries = gi.MemAlloc(count * sizeof(*entries));
    if (!entries) {
        fprintf(stderr, "Region walk: out of memory ordering %u enter events, keeping visit order\n", count);
        return;
    }
    uint32_t live = 0;
    FOR_LOOP(i, count) {
        gameEvent_t *event = G_QueuedEvent(first + i);
        if (event->responseTo) entries[live++] = (walkEnter_t){ .event = *event, .ordinal = i };
    }
    qsort(entries, live, sizeof(*entries), walk_enter_compare);
    /* A later filter can retire a registration. Keep its cleared queue slots inert. */
    uint32_t next = 0;
    FOR_LOOP(i, count) {
        gameEvent_t *event = G_QueuedEvent(first + i);
        if (event->responseTo) *event = entries[next++].event;
    }
    gi.MemFree(entries);
}

void G_QueueWalkEnter(regionWalk_t *walk, edict_t *unit, event_t *registration) {
    /* A teleport, creation or other event published inside a filter breaks the run. */
    if (walk) {
        uint32_t const n = level.events.write;
        if (walk->end != n || walk->region != registration->region || n == level.events.read) {
            G_FinishWalkEnters(walk);
            *walk = (regionWalk_t){ .first = n, .region = registration->region };
        } else {
            event_t *previous = G_QueuedEvent(n - 1)->responseTo;
            if (!previous || previous > registration) walk->unordered = true;
        }
    }
    G_PublishEventResponse(unit, EVENT_GAME_ENTER_REGION, registration);
    if (walk) walk->end = level.events.write;
}
