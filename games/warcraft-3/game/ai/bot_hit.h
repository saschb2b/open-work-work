#ifndef BOT_HIT_H
#define BOT_HIT_H

#include "g_local.h"

#define BOT_FLEE_HERO_FRACTION (1.0f / 3.0f) // life fraction for Hero flight (#868) and Invisibility on hit (#1651)

void G_BotFleeStep(edict_t *unit, edict_t const *foe);
void G_BotUseHitItems(edict_t *unit, edict_t *attacker);
bool G_BotWantsHitRestore(edict_t *unit, edict_t const *item);
bool G_BotNeedsSummon(edict_t *carrier);
void G_BotCaptainReturn(player_t *player, edict_t *const *returning);

#endif
