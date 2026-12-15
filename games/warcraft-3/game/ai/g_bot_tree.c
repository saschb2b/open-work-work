#include "ai/bot_tree.h"
#include "ai/bot_route.h"

#define BOT_TREE_RANGE 1200.0f // world units from town to tree; retail lists 1195.6 but skips 1202.5 (#1296)
#define BOT_TREE_CELL 256.0f // world units per enumeration cell, measured with tied trees across row boundaries

static bool G_BotTreeLive(botTown_t const *town, uint32_t slot) {
    edict_t const *tree = town->trees[slot];
    return tree->inuse && tree->spawn_time == town->tree_spawn[slot] && tree->targtype == TARG_TREE && !M_IsDead(tree);
}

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

/* #1296: filling the list in sorted order kept the wrong ties. A nearer late arrival displaces
 * the first farthest entry in place. Only then does each slot swap with the nearest left. */
static void G_BotListTrees(botTown_t *town) {
    edict_t **nearby = gi.MemAlloc(globals.num_edicts * sizeof(*nearby));
    int32_t dist[BOT_TOWN_TREES];
    uint32_t count = 0;
    FILTER_EDICTS(ent, ent->inuse && ent->targtype == TARG_TREE && !M_IsDead(ent))
        if (Vector2_distance(&town->origin, &ent->s.origin2) <= BOT_TREE_RANGE) nearby[count++] = ent;
    town->ntrees = 0;
    if (!count) {
        gi.MemFree(nearby);
        return;
    }
    qsort(nearby, count, sizeof(*nearby), tree_order);
    botRoutes_t *routes = G_BotRoutes(town->origin, town);
    FOR_LOOP(i, count) {
        int32_t const d = G_BotTreeRoute(routes, nearby[i]);
        if (d < 0) continue;
        uint32_t slot = 0;
        if (town->ntrees < BOT_TOWN_TREES) slot = town->ntrees++;
        else {
            FOR_LOOP(j, BOT_TOWN_TREES) if (dist[j] > dist[slot]) slot = j;
            if (d >= dist[slot]) continue;
        }
        town->trees[slot] = nearby[i];
        dist[slot] = d;
    }
    gi.MemFree(routes);
    gi.MemFree(nearby);
    FOR_LOOP(i, town->ntrees) {
        uint32_t best = i;
        for (uint32_t j = i + 1; j < town->ntrees; j++)
            if (dist[j] < dist[best]) best = j;
        edict_t *tree = town->trees[best];
        town->trees[best] = town->trees[i];
        dist[best] = dist[i];
        town->trees[i] = tree;
        town->tree_spawn[i] = tree->spawn_time;
    }
}

/* #1296. Waiting for the first free worker used the later route grid if the first pass
 * had no workers. A dead slot with no replacement is skipped in place across passes. */
void G_BotPrepareTrees(botTown_t *town) {
    uint32_t live = 0;
    for (uint32_t slot = 0; slot < town->ntrees; slot++) live += G_BotTreeLive(town, slot);
    if (live < town->ntrees || !town->ntrees) {
        /* TODO: #2725. Retail keeps surviving scores during a partial refill. The saved
         * list carries only tree identities and the cursor, so a refill still ranks anew. */
        botTown_t fresh = *town;
        G_BotListTrees(&fresh);
        if (fresh.ntrees > live) *town = fresh;
    }
}

/* Keep the cursor across passes and refills. Five workers took slots 1-5, then the
 * next eight took 6, 7, 8, 1, ..., 5 while the original five kept cutting. */
edict_t *G_BotNextTree(botTown_t *town) {
    for (uint32_t tries = 0; tries < town->ntrees; tries++) {
        uint32_t slot = town->nexttree++ % town->ntrees;
        town->nexttree %= town->ntrees;
        if (G_BotTreeLive(town, slot)) return town->trees[slot];
    }
    return NULL;
}
