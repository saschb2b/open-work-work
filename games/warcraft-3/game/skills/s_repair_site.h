#ifndef S_REPAIR_SITE_H
#define S_REPAIR_SITE_H

#include "g_local.h"

/* Who raises a Human building site and how fast it goes up (#3355, s_repair_site.c). s_repair.c owns the work. */

/* The first builder while he is at work there; NULL: the site stands still. */
edict_t *S_SiteBuilder(edict_t const *building);
/* The worker takes up its hammer at any building: at a site without a first builder it is that one, else it helps. */
void S_SiteJoin(edict_t *ent, edict_t *building);
/* It lays the hammer down, whatever for. Asked of every worker, also of one on its way. */
void S_SiteLeave(edict_t *ent, edict_t *building);
/* Whether a helper takes the site over now, as it has no first builder at one of his looks. */
bool S_SiteTakesOver(edict_t *ent, edict_t const *building);
/* One frame of the first builder's work, his helpers' speed included. true: the building is done. */
bool S_SiteAdvance(edict_t *building);
/* The time in this frame that the helpers pay for: none in the one in which the first builder begins. */
float S_SiteSeconds(edict_t const *building);
/* Whether the worker hammers on a Human site, not paused and not on its way (s_repair.c). */
bool S_RepairWorkerAdvancingHumanConstruction(edict_t const *worker, edict_t const *building);
/* A stun or a pause begins: a worker at repair stops with ENDCAST, any other unit goes on (s_bind.c). */
void S_HoldEndsRepair(edict_t *unit);
/* The worker, at its hammer, walks up again, so that the work begins anew once it is free (s_repair.c). */
void S_RepairStartsOver(edict_t *ent);

#endif
