#ifndef s_timed_aura_state_h
#define s_timed_aura_state_h

#include "common/shared.h"
#include "core/component.h"

typedef enum {
    TIMED_AURA_DEVOTION,
    TIMED_AURA_JANGGO,
    TIMED_AURA_COUNT,
} timedAuraFamily_t;

typedef struct {
    component_t component;
    uint32_t first_check[TIMED_AURA_COUNT];
    uint32_t contacts[TIMED_AURA_COUNT][(MAX_GAME_ENTITIES + 31) / 32];
} timedAuraProvider_t;

typedef struct {
    uint32_t expires, source, serial;
    uint32_t alias, rank;
    float value[2];
} timedAuraEffect_t;

typedef struct {
    component_t component;
    timedAuraEffect_t effect[TIMED_AURA_COUNT];
} timedAuraRecipient_t;

#endif
