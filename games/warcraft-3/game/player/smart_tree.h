#ifndef SMART_TREE_H
#define SMART_TREE_H

#include "g_local.h"

/* A player's right-click on a tree for a unit whose Smart on the tree was refused (player/g_smart_tree.c, #1973). */
bool G_SmartTreeWalk(edict_t *ent, edict_t *tree, bool queued, uint32_t player);

#endif
