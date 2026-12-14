#ifdef BZ_TESTS
/*
 * t_snapshot_scenery_fog.c — G_FowPlayerCanSeeEntity asks scenery neither for invisibility nor for a Faerie Fire
 * mark (#1269): a tree in sight is seen, a tree on unexplored ground stays unseen without its statuses being read, a
 * fogged unit still is scanned, and the replay's
 * observer (player MAX_PLAYERS, BZ_REPLAY_OBSERVER) sees both. Thousands of trees on unexplored ground, each with an empty unit_state, made the scan half the
 * visibility test of every snapshot on Divide and Conquer.
 */

#include "t_utils.h"

uint32_t G_FowTestFaerieScans(void);
void G_FowTestResetFaerieScans(void);

static edict_t *ssf_tree(float x) {
    edict_t *tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), x, 0);
    tree->svflags = (tree->svflags & ~SVF_MONSTER) | SVF_STATIC_SCENERY, tree->s.player = PLAYER_NEUTRAL_PASSIVE;
    G_InitUnitState(tree);
    return tree;
}

TEST(wc3_snapshot_scenery_fog, unexplored_scenery_skips_the_faerie_fire_scan) {
    edict_t *tree, *unit, *seen, *eye;
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    G_FowInit(); G_FowConnectPlayer(0);
    eye = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    eye->s.player = 0, eye->health.value = eye->health.max_value = 100;
    eye->runtime.sight_radius.day = eye->runtime.sight_radius.night = 600.0f;
    seen = ssf_tree(256.0f);
    tree = ssf_tree(900.0f);
    unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 900.0f, 0);
    unit->s.player = 1, unit->health.value = unit->health.max_value = 100;
    G_FowUpdate();
    G_FowTestResetFaerieScans();
    T_ASSERT(G_FowPlayerCanSeeEntity(0, seen));
    T_ASSERT(!G_FowPlayerCanSeeEntity(0, tree));
    T_EQ(G_FowTestFaerieScans(), 0);
    T_ASSERT(!G_FowPlayerCanSeeEntity(0, unit));
    T_EQ(G_FowTestFaerieScans(), 1); /* a fogged unit can still be shown by a mark */
    T_ASSERT(G_FowPlayerCanSeeEntity(MAX_PLAYERS, tree));
    T_ASSERT(G_FowPlayerCanSeeEntity(MAX_PLAYERS, unit));
    G_FowShutdown();
}

#endif
