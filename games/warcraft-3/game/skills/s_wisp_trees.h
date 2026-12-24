#ifndef S_WISP_TREES_H
#define S_WISP_TREES_H

#include "../g_local.h"

/* Which trees Wisps work on, and which one a Wisp takes next (skills/s_wisp_trees.c). */
bool S_WispTreeTaken(edict_t const *tree, edict_t const *except);
uint32_t S_DropWispTrees(edict_t **trees, uint32_t count, edict_t const *except);
edict_t *S_WispNextTree(edict_t *wisp, float range, bool ordered);

#endif
