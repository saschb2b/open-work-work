#ifndef SKILLS_ATTACK_LOST_H
#define SKILLS_ATTACK_LOST_H

#include "g_local.h"

/* How far (world units) the target is beyond the attacker's weapon reach, and whether it is within; s_attack.c. */
float S_AttackReachGap(edict_t const *ent, edict_t const *target);
bool S_AttackReaches(edict_t const *ent, edict_t const *target);
/* A friend's or a camp's call for help, answered as a hit is: the unit's own look round comes when it was due. */
void S_AttackCalled(edict_t *self, edict_t *target);
/* An Attack order whose target died or was removed out of reach (#1737): whether its attacker walks on to it, and the
 * start of that walk. */
bool S_AttackWalksOn(edict_t const *ent, edict_t const *target);
bool S_AttackWalkOn(edict_t *ent, edict_t const *target);
/* Ends `unit`'s own attack without a blow more, its order too: in reach after the backswing, else once it is there. */
void S_AttackLetGo(edict_t *unit);
void S_AttackTargetRemoved(edict_t const *target); // RemoveUnit, while the target still has its place
/* A chase whose target no way leads to (#3160): the place it walks to instead, and whether it keeps the one it has
 * (`flow_fallback_approach`); s_move.c. */
bool S_AttackEndPlace(edict_t *ent, vec2_t *out);
bool S_AttackEndPlaceHolds(edict_t *ent);
/* Whether a chase came to the end of its way out of reach of its target; asked on each step of the chase. */
bool S_AttackChaseIsOver(edict_t *ent);

#endif
