#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

static edict_t *sight_tree(float x, pathTex_t *tex) {
    edict_t *tree = alloc_test_unit(MAKEFOURCC('L','T','l','t'), x, 576);
    tree->s.flags |= EF_FOW_BLOCKER;
    tree->s.scale = 1;
    tree->targtype = TARG_TREE;
    tree->pathtex = tex;
    tree->health.value = tree->health.max_value = 50;
    return tree;
}

/* Lost Temple, forest.j (#1142), translated by whole tiles. The first LTlt is 448 east
 * and 64 north of the Peasant. Adjacent trees cannot carry its light through the grove. */
TEST(wc3_forest, neighboring_trees_do_not_extend_ground_sight) {
    reset_entities();
    setup_test_world();
    G_FowInit();
    G_FowConnectPlayer(0);
    edict_t *scout = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 192, 512);
    scout->s.player = 0;
    scout->health.value = scout->health.max_value = 220;
    scout->runtime.sight_radius.day = scout->runtime.sight_radius.night = 800;
    pathTex_t *tex = gi.MemAlloc(sizeof(*tex) + 16 * sizeof(color32_t));
    tex->width = tex->height = 4;
    FOR_LOOP(i, 16) tex->map[i] = COLOR32_WHITE;
    edict_t *a = sight_tree(640, tex);
    edict_t *b = sight_tree(768, tex);
    vec2_t const edge = { 752, 512 }, beyond = { 768, 512 };
    G_FowUpdate();
    T_ASSERT(G_FowPointIsVisible(0, &edge));
    T_ASSERT(!G_FowPointIsVisible(0, &beyond));
    b->s.flags &= ~EF_FOW_BLOCKER;
    G_FowMarkBlockersDirty();
    G_FowUpdate();
    T_ASSERT(G_FowPointIsVisible(0, &edge));
    T_ASSERT(!G_FowPointIsVisible(0, &beyond));
    a->s.flags &= ~EF_FOW_BLOCKER;
    G_FowMarkBlockersDirty();
    G_FowUpdate();
    T_ASSERT(G_FowPointIsVisible(0, &beyond));
    a->pathtex = b->pathtex = NULL;
    gi.MemFree(tex);
    G_FowShutdown();
}
#endif
