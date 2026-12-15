#ifdef BZ_TESTS
#include "t_utils.h"

/* Lost Temple's open Mercenary Camps with a paused Footman beside the first exit cell.
 * The same two offsets separate the retail and native buyers at Tavern sale b (#1775). */
static void exit_by_footman(float dx, float dy, float advance) {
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
    edict_t *foot = alloc_test_unit(MAKEFOURCC('h','f','o','o'), -176 + dx, -208 + dy);
    camp->movetype = MOVETYPE_NONE;
    camp->pathtex = &tex;
    troll->collision = 32;
    foot->collision = 31;
    foot->movetype = MOVETYPE_STEP;
    foot->s.model = 1;
    gi.LinkEntity(foot);
    T_ASSERT(SP_FindUnitExitPosition(camp, troll, &spot, &angle));
    camp->pathtex = NULL;
    T_FEQ(spot.x, -176 + advance, 0.01f);
    T_FEQ(spot.y, -208, 0.01f);
    reset_entities();
}

TEST(wc3_exit_occupied, clear_south_row) { exit_by_footman(20, -52, 0); }
TEST(wc3_exit_occupied, held_south_row) { exit_by_footman(23, -20, 96); }
#endif
