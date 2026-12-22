#ifndef S_CARGO_QUERY_H
#define S_CARGO_QUERY_H

#include "s_skills.h"

uint32_t S_CargoActorAbilityAlias(edict_t *ent, uint32_t base_code);
uint32_t S_CargoLivingHoldAlias(edict_t *transport);
uint32_t S_CargoHoldAlias(edict_t *transport);
uint32_t S_CargoUnloadInterval(edict_t *transport); /* s_cargo.c: ms between two units let out */
void S_CargoBurrowsOrder(edict_t *clent, cstring_t order); /* s_cargo_drop_all.c: a Burrow button, by its order */
bool S_CorpseCargoTargetValid(edict_t *transport, edict_t *target); /* s_cargo.c: may Get Corpse take it now? */

#endif
