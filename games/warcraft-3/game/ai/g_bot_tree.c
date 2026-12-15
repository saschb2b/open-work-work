#include "ai/bot_tree.h"

#define BOT_TREE_RANGE 1200.0f // world units from town to tree; retail lists 1195.6 but skips 1202.5 (#1296)
#define BOT_TREE_CELL 256.0f // world units per enumeration cell, measured with tied trees across row boundaries

static bool G_BotTreeLive(botTown_t const *town, uint32_t slot) {
    edict_t const *tree = town->trees[slot];
    return tree->inuse && tree->spawn_time == town->tree_spawn[slot] && tree->targtype == TARG_TREE && !M_IsDead(tree);
}

/* At equal distance the first wood pass follows destructable enumeration, not edict allocation.
 * The tree at (512,384) precedes (384,512) in either creation order, but within a cell the newest wins. */
static bool G_BotTreeBefore(edict_t const *tree, float dist, edict_t const *other, vec2_t const *origin) {
    float const d = Vector2_distance(origin, &other->s.origin2);
    if (dist != d) return dist < d;
    vec2_t const a = tree->s.origin2, b = other->s.origin2;
    if (floorf(a.y / BOT_TREE_CELL) != floorf(b.y / BOT_TREE_CELL)) return a.y < b.y;
    if (floorf(a.x / BOT_TREE_CELL) != floorf(b.x / BOT_TREE_CELL)) return a.x < b.x;
    return tree->serial > other->serial;
}

/* TODO(#1296): a delayed first pass and crowded forests can still differ from the nearest eight. */
static void G_BotListTrees(botTown_t *town) {
    town->ntrees = 0;
    FILTER_EDICTS(ent, ent->inuse && ent->targtype == TARG_TREE && !M_IsDead(ent)) {
        float dist = Vector2_distance(&town->origin, &ent->s.origin2);
        uint32_t slot = MIN(town->ntrees, BOT_TOWN_TREES - 1);
        if (dist > BOT_TREE_RANGE) continue;
        if (town->ntrees == BOT_TOWN_TREES && !G_BotTreeBefore(ent, dist, town->trees[slot], &town->origin)) continue;
        for (; slot > 0 && G_BotTreeBefore(ent, dist, town->trees[slot - 1], &town->origin); slot--)
            town->trees[slot] = town->trees[slot - 1];
        town->trees[slot] = ent;
        town->ntrees = MIN(town->ntrees + 1, BOT_TOWN_TREES);
    }
    FOR_LOOP(i, town->ntrees) town->tree_spawn[i] = town->trees[i]->spawn_time;
}

/* The tree the next woodcutter of a town goes to. 1.29.2 lists the town's trees once, at its first wood pass, and
 * sends its woodcutters to the slots in turn across passes, wrapping: five Peasants at the start took slots 1-5 and
 * the eight of the next pass 6, 7, 8, 1, ..., 5, though the first five still cut 1-5. Trees standing up later are not
 * listed. A dead tree's slot is passed over while no live tree is left out of the list; with one left out the list
 * is made afresh and the turn goes on at the same slot number. Every woodcutter went to the nearest tree before. */
edict_t *G_BotNextTree(botTown_t *town) {
    uint32_t live = 0;
    for (uint32_t slot = 0; slot < town->ntrees; slot++) live += G_BotTreeLive(town, slot);
    if (live < town->ntrees || !town->ntrees) {
        botTown_t fresh = *town;
        G_BotListTrees(&fresh);
        if (fresh.ntrees > live) *town = fresh;
    }
    for (uint32_t tries = 0; tries < town->ntrees; tries++) {
        uint32_t slot = town->nexttree++ % town->ntrees;
        town->nexttree %= town->ntrees;
        if (G_BotTreeLive(town, slot)) return town->trees[slot];
    }
    return NULL;
}
