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

#endif
