#ifndef UNITS_TARGET_CHOICE_H
#define UNITS_TARGET_CHOICE_H

#include "server/game.h"

/* target_choice.c: whom a unit takes on by itself (docs/games/warcraft-3/target-choice.md). */
uint64_t G_TargetWeight(edict_t *self, edict_t *target); // 0 for one it never takes on by itself
bool G_MayAcquire(edict_t *self, edict_t const *enemy);
bool G_TurnsToHitter(edict_t *unit, edict_t *hitter);
void G_TargetLookAfter(edict_t *unit, bool hit);
bool G_LookForBetter(edict_t *unit);
bool G_CreepStructureWalk(edict_t *creep);

#endif
