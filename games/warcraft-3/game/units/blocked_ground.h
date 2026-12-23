#ifndef BLOCKED_GROUND_H
#define BLOCKED_GROUND_H

#include "../g_local.h"

/* An order or a fight of its own takes a unit on blocked ground to a free spot nearby, if there is one. */
void G_LeaveBlockedGround(edict_t *ent);
/* Whether a walker on blocked ground has no such spot. */
bool G_BlockedGroundHolds(edict_t *ent);
/* What SetUnitX and SetUnitY leave to the next step. */
void G_SettleRepositionedUnit(edict_t *ent);

#endif
