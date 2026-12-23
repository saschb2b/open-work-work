#ifndef S_CARGO_LOAD_H
#define S_CARGO_LOAD_H

#include "s_skills.h"

/* s_cargo.c: `unit` may board or be taken by `transport` once it is in reach, and the load of an explicit order. */
bool S_CargoBoardTargetValid(edict_t *unit, edict_t *transport);
bool S_CargoTryLoadOrdered(edict_t *transport, edict_t *target);

/* s_cargo.c: a unit's own way aboard. */
bool S_CargoWalkAboard(edict_t *unit, edict_t *transport);
void S_CargoBoardCalled(edict_t *unit, edict_t *transport); /* by a ship: it stands until the ship is there */
bool S_CargoBoards(edict_t const *unit, edict_t const *transport); /* it is on that way */

/* s_cargo_load.c: a transport's Load order, from the walk to the unit to the order's end. */
bool S_CargoOrderLoad(edict_t *transport, edict_t *target);
bool S_CargoLoadMoveLeave(edict_t *transport, abilityCall_t const *call); /* A_MOVE_LEAVE; false: not a load's move */
void S_CargoOrderEnd(edict_t *transport); /* the order is done: no goal, standing */
bool S_CargoIsComing(edict_t const *transport, edict_t const *unit);
bool S_CargoLoadTakes(edict_t *transport, edict_t *unit);
bool S_CargoLoadNextWalks(edict_t *transport, edict_t *unit);

/* s_cargo_fetch.c: units that wait for a transport to come for them. */
bool S_CargoAwait(edict_t *unit, edict_t *transport);
bool S_CargoFetchNext(edict_t *transport);
bool S_CargoFetchLost(edict_t *transport, edict_t *unit);

#endif
