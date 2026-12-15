/*
 * g_smart_tree.c — a player's right-click on a tree with a unit that cannot gather (#1973). 1.29.2 refuses Smart on a
 * tree for a Footman or a Hero, for a script's IssueTargetOrder too (tools/parity/probes/smart-tree.j), yet its
 * right-click walks the unit up to the tree: smart for 2.2 s, then none, about 96 short of the tree's centre
 * (tools/parity/probes/input-smart.j). docs/games/warcraft-3/order-queue.md.
 */
#include "player/smart_tree.h"

/* The canopy is the picked widget, but the point below the cursor can be well clear of the trunk (#2732). */
bool G_SmartTreeWalk(edict_t *ent, edict_t *tree, pointOrderParams_t const *order) {
    if (tree->targtype != TARG_TREE || !G_IsDestructable(tree) || M_IsDead(tree)) return false;
    return unit_issue_point_order(ent, "smart", order);
}
