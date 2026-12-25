#ifndef SKILLS_S_AI_CAST_H
#define SKILLS_S_AI_CAST_H

#include "s_skills.h"

/* What s_ai_cast.c, the cast turns of units without a user, and s_ai_notice.c, their spells that wait for an occasion, ask
 * each other, and the occasions themselves. */
bool S_AICastUnit(edict_t const *unit);
bool S_AICastUsable(edict_t *unit, abilityitem_t const *item, uint32_t level);
bool S_AICastWasted(abilityitem_t const *item, uint32_t level, edict_t *target);
bool S_AISummonOut(edict_t *caster, uint32_t code, uint32_t level); // a summon or an image of the caster's from `code` lives
bool S_AISpellWaits(abilityProc_t proc);
bool S_AISpellShares(uint32_t code);
bool S_AITold(edict_t *unit, edict_t *enemy, edict_t *mate);
bool S_AIHit(edict_t *unit, edict_t *attacker, bool blow);
bool S_AIWatchTick(void); // for all units, once a frame
edict_t *S_WarClubTree(edict_t const *unit); // s_creep_abilities.c; the tree it takes, NULL without one
bool S_SpellOnItsWay(edict_t *unit);

#endif
