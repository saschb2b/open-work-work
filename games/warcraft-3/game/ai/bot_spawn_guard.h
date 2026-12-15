#ifndef BOT_SPAWN_GUARD_H
#define BOT_SPAWN_GUARD_H

#include "g_local.h"

/* Resume an unscripted computer guard's attack-move after Sleep expires. */
void G_BotWakeGuard(edict_t *unit);
bool G_BotFleeGuard(edict_t *unit, edict_t const *attacker);

#endif
