#ifndef S_CHANNEL_END_H
#define S_CHANNEL_END_H

#include "../g_local.h"

/* Death can tear down the cast before the corpse is safe for callbacks.
 * Keep the response and both edict generations on the caller's stack. */
typedef struct {
    gameEvent_t event;
    uint32_t caster_serial, target_serial;
} channelEnd_t;

bool S_TakeChannelEnd(edict_t *caster, channelEnd_t *end);
bool S_TakeWorkCast(edict_t *unit, gameEventPointParams_t *params, vec2_t *point); /* s_work_cast.c, for the above */
/* True while the original edict exists. A deferred corpse still owes its death event. */
bool S_RunChannelEnd(channelEnd_t *end);
void G_RunChannelEndScope(gameEvent_t *event);

#endif
