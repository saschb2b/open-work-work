#include "s_wisp_trees.h"
#include "s_skills.h"
#include "ai/bot_route.h"
#include "ai/bot_tree.h"

/* A Wisp at work sits on its tree, which is no other Wisp's then: 1.29.2 marks the tree as one arrives (0xbbe300). The
 * move and the goal say it here, and a save has both. */
static bool wisp_sits(edict_t const *ent) {
    umove_t const *move = ent->inuse && !M_IsDead(ent) ? ent->currentmove : NULL;
    return move && move->proc == CAbilityWispHarvest && !move->travel;
}

/* Whether a Wisp other than `except` works on the tree. */
bool S_WispTreeTaken(edict_t const *tree, edict_t const *except) {
    FILTER_EDICTS(other, other != except && other->goalentity == tree && wisp_sits(other)) return true;
    return false;
}

/* Takes those trees out of a list and answers how many are left. One pass over the units: asking for each tree went over
 * all of them for every tree of a wood. */
uint32_t S_DropWispTrees(edict_t **trees, uint32_t count, edict_t const *except) {
    FILTER_EDICTS(other, other != except && other->goalentity && wisp_sits(other)) {
        uint32_t kept = 0;
        FOR_LOOP(i, count) if (trees[i] != other->goalentity) trees[kept++] = trees[i];
        count = kept;
    }
    return count;
}

/* The tree a Wisp takes next, the nearest on foot within `range` (0xb79c00): `ordered` for autoharvestlumber, which finds
 * only what the player sees, else instead of the one it gives up. Fix (#3431): it was the nearest in a straight line, and
 * a Wisp in front of a wood took the next tree behind the first ones. */
edict_t *S_WispNextTree(edict_t *wisp, float range, bool ordered) {
    uint32_t count, kept = 0;
    edict_t **trees = G_TreesNear(&MAKE(treesNear_t, .at = wisp->s.origin2, .range = range, .except = wisp), &count);
    FOR_LOOP(i, count)
        if (ordered ? S_HarvestAutoFinds(wisp, trees[i]) : trees[i] != wisp->goalentity) trees[kept++] = trees[i];
    edict_t *next = G_NearestTreeOnFoot(wisp, trees, kept);
    gi.MemFree(trees);
    return next;
}
