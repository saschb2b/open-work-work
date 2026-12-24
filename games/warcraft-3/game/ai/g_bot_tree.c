#include "ai/bot_tree.h"
#include "ai/bot_master.h"
#include "ai/bot_route.h"
#include "skills/s_wisp_trees.h"

#define BOT_TREE_RANGE 1200.0f // world units from town to tree; retail lists 1195.6 but skips 1202.5 (#1296)
#define BOT_TREE_FAR 2000.0f // world units, the same for Hard and Master (#3397); the town's route grid reaches 2048 at least
#define BOT_TREE_CELL 256.0f // world units per enumeration cell, measured with tied trees across row boundaries

/* Newest first within one cell. CM_ReadDoodads prepends records, so the last placement
 * in the file has the lowest serial. Scripted trees follow the placements in creation order. */
static int tree_order(void const *pa, void const *pb) {
    edict_t const *tree = *(edict_t *const *)pa, *other = *(edict_t *const *)pb;
    vec2_t const a = tree->s.origin2, b = other->s.origin2;
    if (floorf(a.y / BOT_TREE_CELL) != floorf(b.y / BOT_TREE_CELL)) return a.y < b.y ? -1 : 1;
    if (floorf(a.x / BOT_TREE_CELL) != floorf(b.x / BOT_TREE_CELL)) return a.x < b.x ? -1 : 1;
    destructable_t const *left = G_GetDestructable(tree), *right = G_GetDestructable(other);
    bool const placed = left && left->map_placed, other_placed = right && right->map_placed;
    if (placed != other_placed) return placed ? 1 : -1;
    int const order = (tree->serial < other->serial) - (tree->serial > other->serial);
    return placed ? -order : order;
}

/* The living trees round a place that no Wisp but `except` works on, in the order 1.29.2 meets them (0x6bf100). The
 * caller frees the list. */
edict_t **G_TreesNear(treesNear_t const *q, uint32_t *count) {
    edict_t **trees = gi.MemAlloc(globals.num_edicts * sizeof(*trees));
    uint32_t found = 0;
    FILTER_EDICTS(ent, ent->inuse && ent->targtype == TARG_TREE && !M_IsDead(ent))
        if (Vector2_distance(&q->at, &ent->s.origin2) <= q->range) trees[found++] = ent;
    found = S_DropWispTrees(trees, found, q->except);
    qsort(trees, found, sizeof(*trees), tree_order);
    *count = found;
    return trees;
}

/* Whether the slot's tree is still the one that joined, felled or not. A removed one's edict may serve another by now. */
static bool G_BotTreeStands(botTree_t const *slot) {
    return slot->tree && slot->tree->inuse && slot->tree->spawn_time == slot->spawn_time && slot->tree->targtype == TARG_TREE;
}

/* The slot of a tree, or the first free one for NULL. Fix (#2998): 1.29.2 (0xabf7f0) empties the slots of gone trees on
 * its way there, and none behind it. Those keep their turn, so of two gone trees at the end of a list the second got a
 * worker (tree-refill.j); ours took every gone tree for a free slot and skipped them all. The trip stays for the sort. */
static botTree_t *G_BotTreeSlot(botTown_t *town, edict_t const *tree) {
    FOR_LOOP(i, BOT_TOWN_TREES) {
        botTree_t *slot = town->trees + i;
        if (!G_BotTreeStands(slot) || M_IsDead(slot->tree)) slot->tree = NULL;
        if (slot->tree == tree) return slot;
    }
    return NULL;
}

/* The farthest listed tree, the first of equals. */
static botTree_t *G_BotFarthestTree(botTown_t *town) {
    botTree_t *far = town->trees;
    FOR_LOOP(i, BOT_TOWN_TREES) if (town->trees[i].trip > far->trip) far = town->trees + i;
    return far;
}

/* #1296: filling the list in sorted order kept the wrong ties. A nearer late arrival displaces
 * the first farthest entry in place. Only then does each slot swap with the nearest left.
 * #2725: a refill is the same fill begun on the standing list. Ranking the survivors anew took the
 * trips of a stand already cut open and moved them. 1.29.2 keeps each listed tree's trip, gives the
 * gone ones' slots to the newcomers in order, and sorts a slot left over by the trip of the tree it held.
 * Waiting for the first free worker used the later route grid if the first pass had no workers. */
static void G_BotListTrees(botTown_t *town, float range) {
    uint32_t count;
    if (!G_BotTreeSlot(town, NULL)) return;
    edict_t **trees = G_TreesNear(&MAKE(treesNear_t, .at = town->origin, .range = range), &count);
    botRoutes_t *routes = NULL; /* the grid takes a while, and most passes with a free slot have nothing to put there */
    FOR_LOOP(i, count) {
        if (G_BotTreeSlot(town, trees[i])) continue;
        if (!routes) routes = G_BotRoutes(town->origin, town);
        int32_t const trip = G_BotTreeRoute(routes, trees[i]);
        if (trip < 0) continue;
        botTree_t *slot = G_BotTreeSlot(town, NULL);
        if (!slot && trip >= (slot = G_BotFarthestTree(town))->trip) continue;
        *slot = MAKE(botTree_t, trees[i], trees[i]->spawn_time, trip);
    }
    if (routes) gi.MemFree(routes);
    gi.MemFree(trees);
    FOR_LOOP(i, BOT_TOWN_TREES) {
        uint32_t best = i;
        for (uint32_t j = i + 1; j < BOT_TOWN_TREES; j++)
            if (town->trees[j].trip < town->trees[best].trip) best = j;
        botTree_t const tree = town->trees[best];
        town->trees[best] = town->trees[i];
        town->trees[i] = tree;
    }
}

/* 1.29.2 lists no tree outside its circle and leaves the crew idle once that is bare. Hard's and Master's go on to the
 * next trees (#3397): on Twisted Meadows an Undead's circle was bare from minute 19 on, with 152 trees up to 600 behind it. */
void G_BotPrepareTrees(bot_t *bot, int32_t id) {
    G_BotListTrees(bot->towns + id, BOT_TREE_RANGE);
    if (G_BotPlaysOurScript(bot)) G_BotListTrees(bot->towns + id, BOT_TREE_FAR);
}

/* Keep the cursor across passes and refills. Five workers took slots 1-5, then the
 * next eight took 6, 7, 8, 1, ..., 5 while the original five kept cutting. A felled tree still in its slot is handed
 * out like the others (0xabee30). */
edict_t *G_BotNextTree(botTown_t *town) {
    FOR_LOOP(i, BOT_TOWN_TREES) {
        botTree_t const *slot = town->trees + town->nexttree;
        town->nexttree = (town->nexttree + 1) % BOT_TOWN_TREES;
        if (G_BotTreeStands(slot)) return slot->tree;
    }
    return NULL;
}
