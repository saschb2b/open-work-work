#ifdef BZ_TESTS

/*
 * t_fow_retail_align.c — Warcraft III 1.29.2 fog-of-war alignment and optimization contracts:
 *   - Flying units (AI_FLYING) see unobstructed over trees, sight blockers and higher cliffs.
 *   - Ground units on lower cliff levels cannot see onto or past higher cliff levels, including
 *     trees perched on the high ground; units on higher cliffs see down onto lower ground freely.
 *   - Steady-state G_FowUpdate() with unchanged visibility leaves dirty_visible_rows clean so the
 *     server emits no redundant delta packets; moving a unit dirties only the changed rows.
 *   - Cached and uncached reveals (with blocker rims and cliffs) remain bit-for-bit identical.
 */

#include "../g_local.h"
#include "shared/test.h"
#include "games/warcraft-3/common/terrain.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void G_FowTestSetRevealCacheEnabled(bool enabled);
void G_FowTestResetRevealCache(void);

static edict_t *fow_unit(uint32_t player, float x, float y, float sight, bool flying) {
    edict_t *ent = alloc_test_unit(MAKEFOURCC('h','f','o','o'), x, y);
    T_NOT_NULL(ent);
    if (!ent) return NULL;
    ent->s.player = player;
    ent->runtime.sight_radius.day = sight;
    ent->runtime.sight_radius.night = sight;
    ent->health.value = ent->health.max_value = 100.0f;
    if (flying) ent->aiflags |= AI_FLYING;
    return ent;
}

static bool fow_visible_at(uint32_t player, float x, float y) {
    uint32_t const cx = G_FowWorldToCellX(x), cy = G_FowWorldToCellY(y);
    return level.fow.players[player].visible[cy * level.fow.width + cx] != 0;
}

/* Set east half of the test terrain (tile column >= edge_tile) to high_level and west half to 0. */
static void fow_set_cliff_step(uint32_t edge_tile, uint8_t high_level) {
    war3mapVertex_t *vertices = (war3mapVertex_t *)world.map->vertices;
    FOR_LOOP(i, world.map->width * world.map->height)
        vertices[i].level = (i % world.map->width) >= edge_tile ? high_level : 0;
}

/* Flying units ignore trees and sight blockers, matching retail 1.29.2. */
TEST(wc3_fow_retail, flying_unit_sees_over_trees) {
    edict_t *flyer, *tree;

    reset_entities();
    setup_test_world();
    G_FowInit();
    G_FowConnectPlayer(0);

    flyer = fow_unit(0, 96.0f, 96.0f, 384.0f, true);
    tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), 160.0f, 96.0f);
    tree->s.flags |= EF_FOW_BLOCKER;
    tree->targtype = TARG_TREE;
    tree->health.value = tree->health.max_value = 100.0f;
    G_FowMarkBlockersDirty();

    G_FowUpdate();
    T_ASSERT(fow_visible_at(0, 160.0f, 96.0f));
    T_ASSERT(fow_visible_at(0, 288.0f, 96.0f)); /* cell directly behind tree is visible to flyer */
    (void)flyer;
    G_FowShutdown();
}

/* Ground units at cliff level 0 cannot see onto cliff level 2 (nor a tree standing on it);
 * high-ground units at level 2 see down onto level 0, and flyers on level 0 see onto level 2. */
TEST(wc3_fow_retail, cliff_blocks_uphill_ground_vision_not_downhill_or_flying) {
    edict_t *low_ground, *high_ground, *flyer, *cliff_tree;

    reset_entities();
    setup_test_world();
    fow_set_cliff_step(4, 2); /* x >= 512 is cliff level 2 */
    G_FowInit();
    G_FowConnectPlayer(0);
    G_FowConnectPlayer(1);
    G_FowConnectPlayer(2);

    /* Player 0: ground unit at x=352 (level 0), looking east toward cliff at x=512. */
    low_ground = fow_unit(0, 352.0f, 192.0f, 512.0f, false);
    /* Tree standing on top of the high cliff at x=544 (level 2): must NOT leak via blocker rim to player 0. */
    cliff_tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), 544.0f, 192.0f);
    cliff_tree->s.flags |= EF_FOW_BLOCKER;
    cliff_tree->targtype = TARG_TREE;
    cliff_tree->health.value = cliff_tree->health.max_value = 100.0f;
    G_FowMarkBlockersDirty();

    /* Player 1: ground unit on high ground at x=672 (level 2), looking west down to level 0. */
    high_ground = fow_unit(1, 672.0f, 512.0f, 512.0f, false);
    /* Player 2: flying unit on low ground at x=352 (level 0), looking east onto level 2. */
    flyer = fow_unit(2, 352.0f, 192.0f, 512.0f, true);

    G_FowUpdate();

    T_ASSERT(fow_visible_at(0, 448.0f, 192.0f));  /* low ground before cliff stays visible */
    T_ASSERT(!fow_visible_at(0, 544.0f, 192.0f)); /* high ground edge and cliff tree stay hidden */
    T_ASSERT(!fow_visible_at(0, 672.0f, 192.0f)); /* behind cliff edge stays hidden */
    T_ASSERT(!fow_visible_at(0, 544.0f, 384.0f)); /* bare high ground with no tree stays hidden */

    T_ASSERT(fow_visible_at(1, 672.0f, 512.0f));  /* high ground sees itself */
    T_ASSERT(fow_visible_at(1, 352.0f, 512.0f));  /* high ground sees downhill freely */

    T_ASSERT(fow_visible_at(2, 544.0f, 192.0f));  /* flyer sees onto high ground */
    T_ASSERT(fow_visible_at(2, 672.0f, 192.0f));  /* flyer sees across high ground */

    (void)low_ground; (void)high_ground; (void)flyer;
    G_FowShutdown();
    reset_entities();
    setup_test_world();
}

/* Steady-state updates where no visible cell changed must not re-dirty visible rows; moving a unit
 * must dirty only the rows whose visibility actually changed. */
TEST(wc3_fow_retail, steady_state_update_dirties_no_visible_rows) {
    edict_t *unit;
    uint32_t dirty = 0;

    reset_entities();
    setup_test_world();
    G_FowInit();
    G_FowConnectPlayer(0);
    unit = fow_unit(0, 256.0f, 256.0f, 256.0f, false);

    G_FowUpdate();
    memset(level.fow.players[0].dirty_visible_rows, 0, level.fow.height);
    memset(level.fow.players[0].dirty_explored_rows, 0, level.fow.height);

    G_FowUpdate(); /* nothing moved */
    FOR_LOOP(y, level.fow.height) {
        if (level.fow.players[0].dirty_visible_rows[y]) dirty++;
        if (level.fow.players[0].dirty_explored_rows[y]) dirty++;
    }
    T_EQ(dirty, 0u);

    /* Move unit east by 192 units on the same row band; only affected rows should dirty. */
    unit->s.origin.x = unit->s.origin2.x = 448.0f;
    G_FowUpdate();
    FOR_LOOP(y, level.fow.height)
        if (level.fow.players[0].dirty_visible_rows[y]) dirty++;
    T_ASSERT(dirty > 0 && dirty < level.fow.height);
    G_FowShutdown();
}

/* Cached span reveals (including blocker rims and cliffs) must match uncached reveals bit-for-bit. */
TEST(wc3_fow_retail, cached_reveal_matches_uncached_with_blockers_and_cliffs) {
    uint32_t cells;
    uint8_t *uncached_vis;

    reset_entities();
    setup_test_world();
    fow_set_cliff_step(6, 2);
    G_FowInit();
    G_FowConnectPlayer(0);

    FOR_LOOP(i, 12) {
        edict_t *tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'),
            256.0f + (float)(i % 4) * 192.0f, 192.0f + (float)(i / 4) * 192.0f);
        tree->s.flags |= EF_FOW_BLOCKER;
        tree->targtype = TARG_TREE;
        tree->health.value = tree->health.max_value = 100.0f;
    }
    G_FowMarkBlockersDirty();
    fow_unit(0, 320.0f, 320.0f, 512.0f, false);
    fow_unit(0, 320.0f, 320.0f, 512.0f, false); /* duplicate position hits cache */
    fow_unit(0, 832.0f, 320.0f, 512.0f, false); /* high ground looking down */

    cells = level.fow.width * level.fow.height;
    uncached_vis = malloc(cells);
    T_NOT_NULL(uncached_vis);
    if (!uncached_vis) { G_FowShutdown(); return; }

    G_FowTestSetRevealCacheEnabled(false);
    G_FowUpdate();
    memcpy(uncached_vis, level.fow.players[0].visible, cells);

    G_FowTestResetRevealCache();
    G_FowTestSetRevealCacheEnabled(true);
    G_FowUpdate(); /* miss + store */
    T_ASSERT(!memcmp(uncached_vis, level.fow.players[0].visible, cells));
    G_FowUpdate(); /* cache hit */
    T_ASSERT(!memcmp(uncached_vis, level.fow.players[0].visible, cells));

    free(uncached_vis);
    G_FowShutdown();
    reset_entities();
    setup_test_world();
}

#endif
