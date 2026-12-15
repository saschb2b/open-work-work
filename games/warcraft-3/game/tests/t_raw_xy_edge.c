#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_raw_xy_edge, idle_troll_stays_on_open_cell_beside_blocker) {
    uint8_t cells[16 * 16] = {0};
    reset_entities();
    setup_test_world();
    cells[8 * 16 + 7] = CM_PATHING_UNWALKABLE;
    CM_SetupTestPathmap(16, 16, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = {0, 0}, .max = {512, 512}));
    T_ASSERT(run_test_jass(
        "function place takes unit u returns nothing\n"
        "  call SetUnitX(u, 272.0)\n"
        "  call SetUnitY(u, 272.0)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\nendfunction\n"));
    edict_t *troll = alloc_test_unit(FS_SLKKey("nftb"), 144, 400);
    troll->svflags |= SVF_MONSTER;
    troll->movetype = MOVETYPE_STEP;
    troll->collision = 32;
    jass_pushfunction(level.vm, jass_functionbyname(level.vm, "place"));
    jass_pushlighthandle(level.vm, troll, "unit");
    jass_call(level.vm, 1);
    T_ASSERT(troll->reposition_pending);
    T_ASSERT(CM_PointIsPathableForRadius(&troll->s.origin2, 0));
    T_ASSERT(!CM_PointIsPathableForRadius(&troll->s.origin2, troll->collision));
    G_RunEntities();
    T_ASSERT(!troll->reposition_pending);
    T_FEQ(troll->s.origin2.x, 272, 0.001f);
    T_FEQ(troll->s.origin2.y, 272, 0.001f);
    T_EQ(G_GetCurrentOrderId(troll), 0u);
}
#endif
