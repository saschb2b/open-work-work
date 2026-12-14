/*
 * ed_creeplevel.h - the Unit palette's creep levels (ed_creeplevel.c, docs/editor/creep-levels.md): which races are
 * creeps, the level badge on a creep's icon. ed_unit.c lists and filters them.
 */
#ifndef ed_creeplevel_h
#define ed_creeplevel_h

#include "ed_unit.h"

bool Ed_CreepRace(uint32_t race);
void Ed_CreepBadge(edUnitObj_t const *o, struct nk_rect icon);

#endif
