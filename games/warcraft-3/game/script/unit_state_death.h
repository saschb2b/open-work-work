#ifndef SCRIPT_UNIT_STATE_DEATH_H
#define SCRIPT_UNIT_STATE_DEATH_H

#include <stdint.h>

struct edict_s;

void G_RunJassUnitDeathEventsNow(struct edict_s *unit, uint32_t first);

/* Finish a death caused by a JASS life or maximum-life write before the setter returns. */
void G_JassUnitStateDeath(struct edict_s *unit);

#endif
