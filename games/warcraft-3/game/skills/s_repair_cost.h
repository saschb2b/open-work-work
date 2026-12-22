#ifndef S_REPAIR_COST_H
#define S_REPAIR_COST_H

#include "g_local.h"

/* What a repair costs and when the player is asked for it (#3322, s_repair_cost.c). s_repair.c owns the work. */

/* The seconds the price and the life of a finished target are spread over, before the ability's DataB. */
float S_RepairSeconds(UnitBalance_t const *balance);
/* At work on a building site, not on the way to it, beside the first builder, who pays nothing. */
bool S_RepairHelps(edict_t const *ent, edict_t const *building);
/* The command error for the first resource the player has none of though the repair costs it; NULL: none is missing. */
cstring_t S_RepairShort(edict_t const *ent, edict_t const *building, uint32_t code, bool primary);
/* The worker begins. false: one of the resources is missing, and the work must not start. */
bool S_RepairPayFirst(edict_t *ent, edict_t const *building);
/* It has worked for so long. false: one is missing, and the work is over, at a building site for every helper. */
bool S_RepairPay(edict_t *ent, edict_t const *building, float seconds);
/* A helper has left the building site: the others go on. */
void S_RepairHelperLeft(edict_t const *building);
/* One of the helpers is the first builder now: the others begin anew. */
void S_RepairBuilderChanged(edict_t const *building);

#endif
