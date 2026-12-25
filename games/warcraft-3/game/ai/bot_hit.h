#ifndef BOT_HIT_H
#define BOT_HIT_H

#include "g_local.h"

#define BOT_FLEE_HERO_FRACTION (1.0f / 3.0f) // life fraction for Hero flight (#868) and Invisibility on hit (#1651)

bool G_BotFleeStep(edict_t *unit, edict_t const *foe); // it runs from `foe` whatever its life
bool G_BotFleeHit(edict_t *unit, edict_t *foe); // it steps back from a hit when its script's policy and its life say so
edict_t *G_BotMainHall(player_t *player);
void G_BotTeleportHit(edict_t *unit, edict_t *attacker, float life);
bool G_BotReadingPortal(edict_t const *unit); // no order of the computer's may break its teleport

#endif
