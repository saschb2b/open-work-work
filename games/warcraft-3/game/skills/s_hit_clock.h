#ifndef S_HIT_CLOCK_H
#define S_HIT_CLOCK_H

#include "../g_local.h"

/* Transient deadlines for the current timer pass, reconstructed from live moves each frame. */
static inline uint32_t S_CastTime(void) { return level.timer_at ? level.timer_at : G_Time(); }
void S_CollectFrameHits(void);
bool S_NextFrameHit(uint64_t *remaining);
void S_RunFrameHit(void);
bool S_CastFrameDeadline(edict_t *ent, uint64_t *remaining);
bool S_IsTimedBolt(edict_t const *ent);
bool S_InstantShotPending(edict_t *ent);
void S_ReleaseInstantShot(edict_t *ent);

#endif
