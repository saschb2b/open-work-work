#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);
void CM_SetupTestWorldBounds(box2_t const *bounds);

/* open-disk.j on an empty, level map (#1152). */
static bool sees_offset(int x, int y) {
    return G_FowPointIsVisible(0, &(vec2_t){ x, y });
}

TEST(wc3_open_sight, scout_and_edges_advance_by_whole_tiles) {
    reset_entities();
    setup_test_world();
    CM_SetupTestWorldBounds(&(box2_t){ .min = { -2048, -2048 }, .max = { 2048, 2048 } });
    G_FowInit();
    G_FowConnectPlayer(0);
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 0, 0);
    unit->s.player = 0;
    unit->health.value = unit->health.max_value = 220;
    FOR_LOOP(day, 2) {
        unit->runtime.sight_radius.day = unit->runtime.sight_radius.night = day ? 800 : 600;
        int const edge = day ? 768 : 640;
        FOR_LOOP(i, 4) {
            unit->s.origin.x = i * 48;
            int const shift = i == 3 ? 128 : 0;
            G_FowUpdate();
            T_ASSERT(sees_offset(shift + edge + 112, 0));
            T_ASSERT(!sees_offset(shift + edge + 128, 0));
            T_ASSERT(sees_offset(shift - edge, 0));
            T_ASSERT(!sees_offset(shift - edge - 16, 0));
        }
    }
    /* A Mortar Team at night and a Flying Machine at night both reach nine tiles.
     * Only the ground unit has a shorter clockwise edge in each quadrant. */
    unit->s.origin2 = (vec2_t){ 0, 0 };
    unit->runtime.sight_radius.day = unit->runtime.sight_radius.night = 1200;
    G_FowUpdate();
    T_ASSERT(sees_offset(128, 9 * 128));
    T_ASSERT(!sees_offset(256, 9 * 128));
    T_ASSERT(sees_offset(-256, 9 * 128));
    T_ASSERT(!sees_offset(-256, -9 * 128));
    unit->aiflags |= AI_FLYING;
    unit->runtime.sight_radius.day = unit->runtime.sight_radius.night = 1100;
    G_FowUpdate();
    T_ASSERT(sees_offset(256, 9 * 128));
    T_ASSERT(sees_offset(-256, 9 * 128));
    T_ASSERT(sees_offset(-256, -9 * 128));
    T_ASSERT(!sees_offset(384, 9 * 128));
    G_FowShutdown();
    setup_test_world();
}
#endif
