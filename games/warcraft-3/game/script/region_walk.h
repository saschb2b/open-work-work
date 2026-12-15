#ifndef SCRIPT_REGION_WALK_H
#define SCRIPT_REGION_WALK_H

#include "g_local.h"

typedef struct {
    uint32_t first, end;
    handle_t region;
    bool unordered;
} regionWalk_t;

void G_QueueWalkEnter(regionWalk_t *walk, edict_t *unit, event_t *registration);
void G_FinishWalkEnters(regionWalk_t *walk);
typedef struct { float first, stride; } walkTiming_t;
void G_RunEntityFrame(void);
void G_TouchTriggers(edict_t *ent, regionWalk_t *walk);
vec2_t G_WalkCrossing(edict_t *unit, vec2_t end, walkTiming_t timing);

#endif
