#ifdef BZ_TESTS
/*
 * t_snapshot_visibility.c — G_FowPlayerCanSeeEntity, the question every snapshot asks of every edict (#1269), asks
 * for a Faerie Fire mark only where the mark can change the answer: an entity in a cell the player sees is visible
 * unless it is invisible to them, and only a fogged one can be shown by the mark. It scanned the statuses of every
 * edict first, ~93,000 times a tick on Divide and Conquer, and found a mark in almost none.
 */

#include "t_utils.h"

uint32_t G_FowTestFaerieScans(void);
void G_FowTestResetFaerieScans(void);

static edict_t *svis_unit(uint32_t player, float x, float sight) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, 0);
    unit->s.player = player;
    unit->health.value = unit->health.max_value = 100;
    unit->runtime.sight_radius.day = unit->runtime.sight_radius.night = sight;
    return unit;
}

TEST(wc3_snapshot_visibility, seen_cells_skip_the_faerie_fire_scan) {
    edict_t *near, *far;
    reset_entities(); setup_test_world(); level.time = 1000;
    memset(level.alliances, 0, sizeof(level.alliances));
    G_FowInit(); G_FowConnectPlayer(0);
    svis_unit(0, 0, 600.0f);
    near = svis_unit(1, 256.0f, 0.0f);
    far = svis_unit(1, 900.0f, 0.0f);
    G_FowUpdate();
    G_FowTestResetFaerieScans();
    T_ASSERT(G_FowPlayerCanSeeEntity(0, near));
    T_EQ(G_FowTestFaerieScans(), 0);
    T_ASSERT(!G_FowPlayerCanSeeEntity(0, far));
    T_EQ(G_FowTestFaerieScans(), 1); /* only the fogged one can be shown by a mark */
    G_FowShutdown();
}

#endif
