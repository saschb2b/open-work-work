#ifndef SCRIPT_REGION_WALK_H
#define SCRIPT_REGION_WALK_H

#include "g_local.h"

typedef struct {
    uint32_t first, end;
    handle_t region;
    bool unordered;
} regionWalk_t;

/* What a newly made unit still owes the event triggers (edict_t.arrival, saved with it). One that was in play already,
 * raised or revived, owes nothing. */
typedef enum {
    ARRIVAL_NONE,
    ARRIVAL_ENTER,      /* just made: the filters of the regions it stands in have not run */
    ARRIVAL_RANGE,      /* entered: the next entity pass takes it as new to every watched unit's range */
    ARRIVAL_RANGE_CHECK /* that pass */
} unitArrival_t;

/* A queued enter event with its place in the queue, for sorting by registration. */
typedef struct {
    gameEvent_t event;
    uint32_t ordinal;
} walkEnter_t;

int G_CompareEnters(void const *a, void const *b);
unitArrival_t G_NextArrival(unitArrival_t arrival);
bool G_InRangeEntered(edict_t const *a, edict_t const *b, float range);
bool G_ArrivalsLast(gameEvent_t *reached);
void G_UnitCrossed(edict_t *ent, vec2_t const *old_position);
void G_QueueWalkEnter(regionWalk_t *walk, edict_t *unit, event_t *registration);
void G_FinishWalkEnters(regionWalk_t *walk);
typedef struct { float first, stride; } walkTiming_t;
void G_RunEntityFrame(void);
void G_TouchTriggers(edict_t *ent, regionWalk_t *walk);
vec2_t G_WalkCrossing(edict_t *unit, vec2_t end, walkTiming_t timing);

#endif
