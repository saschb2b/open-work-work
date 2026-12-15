#ifndef s_timed_aura_h
#define s_timed_aura_h

#include "g_local.h"

#define TIMED_DEVOTION_ABILITY MAKEFOURCC('A', 'H', 'a', 'd')
#define TIMED_JANGGO_ABILITY MAKEFOURCC('A', 'I', 'a', 'e')

typedef struct {
    edict_t *unit;
    uint32_t alias, rank;
    timedAuraFamily_t family;
} timedAuraSource_t;

void S_TimedAuraOwnershipChanged(edict_t *unit);
bool S_TimedAuraSourceOwns(edict_t const *unit, uint32_t alias);
timedAuraSource_t const *S_TimedAuraSources(uint32_t *count);
bool S_DevotionAuraSourceActive(edict_t const *unit);
bool S_FriendlyAuraReaches(edict_t *source, edict_t *recipient, abilityLevel_t const *row);
void S_UpdateTimedAuras(void);
void S_ResetTimedAuras(void);
timedAuraEffect_t const *S_TimedAuraEffect(edict_t *unit, timedAuraFamily_t family);
void S_RemoveTimedDevotionAura(edict_t *unit);

#endif
