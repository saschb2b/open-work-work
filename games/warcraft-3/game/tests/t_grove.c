#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

/* Lost Temple translated by (-1408,6400). The trees immediately north and east
 * of the Peasant reproduce the grove edge sampled in sight-range.j (#1171). */
TEST(wc3_grove, partial_cover_keeps_the_same_tile_edges_as_open_ground) {
    reset_entities();
    setup_test_world();
    G_FowInit();
    G_FowConnectPlayer(0);
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 192, 0);
    unit->s.player = 0;
    unit->health.value = unit->health.max_value = 220;
    pathTex_t *tex = gi.MemAlloc(sizeof(*tex) + 16 * sizeof(color32_t));
    tex->width = tex->height = 4;
    FOR_LOOP(i, 16) tex->map[i] = COLOR32_WHITE;
    vec2_t const trees[] = { {640,64}, {768,64}, {448,192}, {576,192}, {384,320}, {512,320}, {576,448} };
    edict_t *grove[7];
    FOR_LOOP(i, 7) {
        edict_t *tree = grove[i] = alloc_test_unit(MAKEFOURCC('L','T','l','t'), trees[i].x, trees[i].y);
        tree->s.flags |= EF_FOW_BLOCKER;
        tree->s.scale = 1;
        tree->targtype = TARG_TREE;
        tree->pathtex = tex;
        tree->health.value = tree->health.max_value = 50;
    }
    FOR_LOOP(day, 2) {
        int const north = day ? 896 : 768;
        unit->runtime.sight_radius.day = unit->runtime.sight_radius.night = day ? 800 : 600;
        FOR_LOOP(i, 4) {
            unit->s.origin.x = 192 + i * 48;
            int const west = (i < 2 ? 128 : 256) - (day ? 768 : 640);
            G_FowUpdate();
            T_ASSERT(G_FowPointIsVisible(0, &(vec2_t){ west, 0 }));
            T_ASSERT(!G_FowPointIsVisible(0, &(vec2_t){ west - 16, 0 }));
            T_ASSERT(G_FowPointIsVisible(0, &(vec2_t){ 192, north - 16 }));
            T_ASSERT(!G_FowPointIsVisible(0, &(vec2_t){ 192, north }));
            T_ASSERT(G_FowPointIsVisible(0, &(vec2_t){ 752, 0 }));
            T_ASSERT(!G_FowPointIsVisible(0, &(vec2_t){ 768, 0 }));
        }
    }
    FOR_LOOP(i, 7) grove[i]->pathtex = NULL;
    gi.MemFree(tex);
    G_FowShutdown();
}
#endif
