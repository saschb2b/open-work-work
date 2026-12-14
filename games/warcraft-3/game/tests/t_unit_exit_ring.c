#ifdef BZ_TESTS
/* Where a trained or sold unit appears beside its producer (#1775). 1.29.2 measured by probe unit-exit-spot.j on
 * open ground: a 12x12 Barracks let two Footmen (collision 16) out at (-176,-208) and (-112,-208) from its origin, a
 * 12x12 Tavern three Heroes (collision 32) at (-176,-208), (-80,-208) and (16,-208), and a 16x16 Castle a Peasant at
 * (-240,-272). Ours used 64-unit rings around the origin: (-192,-192), (-128,-192) and Heroes 64 apart. */
#include "t_utils.h"

/* A producer at the origin of a walkable 2048-unit test map, its SIZExSIZE pathing texture fully authored. */
static edict_t *uer_producer(int size) {
    enum { CELLS = 64 };
    static uint8_t pathmap[CELLS * CELLS];
    pathTex_t *tex = gi.MemAlloc(sizeof(pathTex_t) + size * size * sizeof(color32_t));
    edict_t *producer;
    reset_entities();
    setup_test_world();
    memset(pathmap, 0, sizeof(pathmap));
    CM_SetupTestPathmap(CELLS, CELLS, pathmap);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { -1024.0f, -1024.0f }, .max = { 1024.0f, 1024.0f }));
    producer = alloc_test_unit(MAKEFOURCC('h','b','a','r'), 0.0f, 0.0f);
    producer->movetype = MOVETYPE_NONE;
    tex->width = tex->height = (uint16_t)size;
    FOR_LOOP(i, size * size) tex->map[i] = (color32_t){ .r = 0xff, .b = 0xff };
    producer->pathtex = tex;
    return producer;
}

static void uer_release(edict_t *producer) {
    gi.MemFree(producer->pathtex);
    producer->pathtex = NULL;
}

/* Let a unit of COLLISION out and stand it at its exit, as the sale and the training queue do. */
static vec2_t uer_leave(edict_t *producer, float collision) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0.0f, 0.0f);
    vec2_t exit = { 0 };
    float angle;
    unit->collision = collision;
    T_ASSERT(SP_FindUnitExitPosition(producer, unit, &exit, &angle));
    unit->s.origin2 = exit;
    unit->movetype = MOVETYPE_STEP;
    unit->s.model = 1;
    return exit;
}

TEST(wc3_unit_exit, footmen_leave_a_barracks_on_the_measured_spots) {
    edict_t *producer = uer_producer(12);
    vec2_t a = uer_leave(producer, 16.0f), b = uer_leave(producer, 16.0f);
    T_FEQ(a.x, -176.0f, 0.01f); T_FEQ(a.y, -208.0f, 0.01f);
    T_FEQ(b.x, -112.0f, 0.01f); T_FEQ(b.y, -208.0f, 0.01f);
    uer_release(producer);
}

TEST(wc3_unit_exit, heroes_leave_a_tavern_96_apart) {
    edict_t *producer = uer_producer(12);
    vec2_t a = uer_leave(producer, 32.0f), b = uer_leave(producer, 32.0f), c = uer_leave(producer, 32.0f);
    T_FEQ(a.x, -176.0f, 0.01f); T_FEQ(a.y, -208.0f, 0.01f);
    T_FEQ(b.x, -80.0f, 0.01f); T_FEQ(b.y, -208.0f, 0.01f);
    T_FEQ(c.x, 16.0f, 0.01f); T_FEQ(c.y, -208.0f, 0.01f);
    uer_release(producer);
}

TEST(wc3_unit_exit, a_castle_lets_out_past_its_whole_texture) {
    edict_t *producer = uer_producer(16);
    vec2_t a = uer_leave(producer, 16.0f);
    T_FEQ(a.x, -240.0f, 0.01f); T_FEQ(a.y, -272.0f, 0.01f);
    uer_release(producer);
}
#endif
