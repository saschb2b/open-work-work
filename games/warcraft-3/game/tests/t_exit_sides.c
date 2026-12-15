#ifdef BZ_TESTS
#include "t_utils.h"

static void es_block(float x, float y) {
    edict_t *unit = alloc_test_unit(MAKEFOURCC('n','f','t','b'), x, y);
    unit->collision = 32;
    unit->movetype = MOVETYPE_STEP;
    unit->s.model = 1;
    gi.LinkEntity(unit);
}

/* Paused Trolls at Lost Temple's two open Camps hold the south row, then the east side too.
 * The last southern blocker at the second site lands one cell farther south. */
static void es_exit(bool east) {
    enum { SIDE = 64 };
    static uint8_t cells[SIDE * SIDE];
    pathTex_t tex = { .width = 12, .height = 12 };
    vec2_t spot;
    float angle;
    reset_entities();
    setup_test_world();
    CM_SetupTestPathmap(SIDE, SIDE, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { -1024, -1024 }, .max = { 1024, 1024 }));
    edict_t *camp = alloc_test_unit(MAKEFOURCC('n','m','e','r'), 0, 0);
    edict_t *troll = alloc_test_unit(MAKEFOURCC('n','f','t','b'), 0, 0);
    camp->movetype = MOVETYPE_NONE;
    camp->pathtex = &tex;
    troll->collision = 32;
    for (int i = 0; i < 4; i++) {
        es_block(-144 + 96 * i, east && i == 3 ? -240 : -208);
        if (east) es_block(208, -144 + 96 * i);
    }
    bool const found = SP_FindUnitExitPosition(camp, troll, &spot, &angle);
    camp->pathtex = NULL;
    T_ASSERT(found);
    T_FEQ(spot.x, 240, 0.01f);
    T_FEQ(spot.y, east ? 240 : -208, 0.01f);
    reset_entities();
}

TEST(wc3_exit_sides, south_occupied) { es_exit(false); }
TEST(wc3_exit_sides, south_and_east_occupied) { es_exit(true); }
#endif
