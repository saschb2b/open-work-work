#ifndef SKILLS_S_FORKED_LIGHTNING_H
#define SKILLS_S_FORKED_LIGHTNING_H

#include "g_local.h"

#define FORK_MAX_TARGETS 256 // units; bounds the storage for sorting one cast's targets by distance

/* One cast of Forked Lightning, made or only weighed (s_ai_notice.c). */
typedef struct {
    edict_t *caster, *target;
    uint32_t code, level;
} forkCast_t;

/* Whom it strikes, the aimed one first: DataB at most, `hits` holds FORK_MAX_TARGETS. */
uint32_t S_ForkedLightningHits(forkCast_t const *cast, edict_t **hits);

#endif
