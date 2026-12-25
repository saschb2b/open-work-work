#ifndef S_AI_CROWD_H
#define S_AI_CROWD_H

#include "g_local.h"

/* Who stands round a point, as a computer's unit counts before it uses something there. Filled by S_AICrowd and read by
 * the rules of ai/g_bot_item_rules.c and s_ai_spell_rules.c. */
typedef struct {
    uint32_t friends, enemies; /* the unit itself is one of the friends */
    uint32_t ground, moving; /* of the enemies: on the ground, on their way somewhere */
    uint32_t armed, buildings, asleep; /* of the enemies: with a weapon and no worker, buildings, asleep or stunned */
} aiCrowd_t;

/* `immune`: units no spell can touch count too. */
aiCrowd_t S_AICrowd(edict_t *unit, vec2_t const *at, float radius, bool immune);

#endif
