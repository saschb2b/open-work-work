#ifndef BOT_UNITS_H
#define BOT_UNITS_H

#include "g_local.h"

edict_t *const *G_BotUnits(void);

/* The entry behind `ent`, which stood at `at`. The list is made anew under a walk whose body makes something and asks for
 * units again: the walk went on at its old place there and passed over a shop beside one that had sold (#1575). */
static inline edict_t *const *G_BotUnitNext(edict_t *const *at, edict_t const *ent) {
    if (*at == ent) return at + 1;
    for (at = G_BotUnits(); *at && *at <= ent; at++);
    return at;
}

/* FILTER_EDICTS over the units alone, in the same order. A unit freed since the list was made is still in it, so
 * CONDITION has to ask inuse, as every walk of the edicts does. */
#define FILTER_BOT_UNITS(ENT, CONDITION) \
for (edict_t *const *ENT##_at = G_BotUnits(), *ENT; (ENT = *ENT##_at); ENT##_at = G_BotUnitNext(ENT##_at, ENT)) if (CONDITION)

void G_BotUnitsReset(void);
#ifdef BZ_TESTS
uint32_t G_TestBotUnitWalks(void);
#endif

#endif
