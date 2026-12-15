#ifndef SCRIPT_UNIT_STATE_DEATH_H
#define SCRIPT_UNIT_STATE_DEATH_H

struct edict_s;

/* Finish a death caused by a JASS life or maximum-life write before the setter returns. */
void G_JassUnitStateDeath(struct edict_s *unit);

#endif
