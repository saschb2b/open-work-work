#include "ai/bot_tree.h"

#define BOT_TREE_RANGE 1200.0f // world units from town to tree; retail lists 1195.6 but skips 1202.5 (#1296)

static bool G_BotTreeLive(botTown_t const *town, uint32_t slot) {
    edict_t const *tree = town->trees[slot];
    return tree->inuse && tree->spawn_time == town->tree_spawn[slot] && tree->targtype == TARG_TREE && !M_IsDead(tree);
}

/* TODO(#1296): retail's order and choice among more than eight nearby trees remain unknown.
 * Keep the nearest first within the measured circle. The unbounded search sent workers across the map. */
static void G_BotListTrees(botTown_t *town) {
    town->ntrees = 0;
    FILTER_EDICTS(ent, ent->inuse && ent->targtype == TARG_TREE && !M_IsDead(ent)) {
        float dist = Vector2_distance(&town->origin, &ent->s.origin2);
        uint32_t slot = MIN(town->ntrees, BOT_TOWN_TREES - 1);
        if (dist > BOT_TREE_RANGE) continue;
        if (town->ntrees == BOT_TOWN_TREES && dist >= Vector2_distance(&town->origin, &town->trees[slot]->s.origin2))
            continue;
        for (; slot > 0 && Vector2_distance(&town->origin, &town->trees[slot - 1]->s.origin2) > dist; slot--)
            town->trees[slot] = town->trees[slot - 1], town->tree_spawn[slot] = town->tree_spawn[slot - 1];
        town->trees[slot] = ent; town->tree_spawn[slot] = ent->spawn_time;
        town->ntrees = MIN(town->ntrees + 1, BOT_TOWN_TREES);
    }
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
