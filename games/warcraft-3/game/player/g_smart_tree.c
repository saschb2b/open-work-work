/*
 * g_smart_tree.c — a player's right-click on a tree with a unit that cannot gather (#1973). 1.29.2 refuses Smart on a
 * tree for a Footman or a Hero, for a script's IssueTargetOrder too (tools/parity/probes/smart-tree.j), yet its
 * right-click walks the unit up to the tree: smart for 2.2 s, then none, about 96 short of the tree's centre
 * (tools/parity/probes/input-smart.j). docs/games/warcraft-3/order-queue.md.
 */
#include "player/smart_tree.h"

/* Fix (#1973): give the unit a Smart order at the live tree's point, which it walks to and stops short of where the
 * tree blocks. The right-click did nothing for it before. True when the unit took the order. */
bool G_SmartTreeWalk(edict_t *ent, edict_t *tree, bool queued, uint32_t player) {
    if (tree->targtype != TARG_TREE || !G_IsDestructable(tree) || M_IsDead(tree)) return false;
    return G_IssueUnitPointOrder(ent, "smart", &tree->s.origin2, queued, player, 0.0f);
}
