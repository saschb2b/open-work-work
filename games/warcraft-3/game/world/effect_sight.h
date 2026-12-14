/* world/effect_sight.h - which players' snapshots carry a special effect (world/g_effect_sight.c, #2138,
 * docs/architecture/fog-leaks.md). */
#ifndef WORLD_EFFECT_SIGHT_H
#define WORLD_EFFECT_SIGHT_H

#include "g_local.h"

/* Whether player's snapshot carries effect, an edict with UNIT_FLAG_SPECIAL_EFFECT; BZ_REPLAY_OBSERVER sees all. */
bool G_EffectInSnapshot(uint32_t player, edict_t const *effect);

#endif
