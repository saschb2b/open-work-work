#ifdef BZ_TESTS
#include "t_drop_item_pawn.h"

/* The shop blocks its centre. Optionally seal the approach with a wall across the map. */
static void pawn_south(dipFix_t *f, bool wall) {
    enum { SIDE = 64 };
    static uint8_t cells[SIDE * SIDE];
    dip_setup(f, 0, 175, 0, 0);
    level.time = 1000;
    memset(cells, 0, sizeof(cells));
    for (int y = 27; y < 37; y++)
        for (int x = 27; x < 37; x++)
            cells[y * SIDE + x] = CM_PATHING_UNWALKABLE;
    if (wall) memset(cells + 24 * SIDE, CM_PATHING_UNWALKABLE, SIDE);
    CM_SetupTestPathmap(SIDE, SIDE, cells);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { -1024, -1024 }, .max = { 1024, 1024 }));
    f->hero->s.origin2.y = -306;
    f->hero->facing = M_PI / 2;
    gi.LinkEntity(f->hero);
}

TEST(wc3_pawn_approach, wall_before_reach_keeps_the_item) {
    dipFix_t f;
    pawn_south(&f, true);
    T_ASSERT(G_OrderPawnItem(f.hero, f.item, f.shop));
    FOR_LOOP(i, DIP_FRAMES) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
    T_ASSERT(G_InventoryItem(f.hero, 0) == f.item);
    T_EQ(dip_gold(&f), 0);
    reset_entities();
}

TEST(wc3_pawn_approach, south_walk_keeps_its_bearing) {
    dipFix_t f;
    pawn_south(&f, false);
    T_ASSERT(G_OrderPawnItem(f.hero, f.item, f.shop));
    FOR_LOOP(i, 3) {
        T_EQ(G_ScriptCurrentOrderId(f.hero), G_OrderId("dropitem"));
        T_EQ(dip_gold(&f), 0);
        level.time += FRAMETIME;
        G_RunEntities();
        T_FEQ(f.hero->s.origin2.x, 0, 0.01f);
    }
    T_ASSERT(f.hero->s.origin2.y >= -DIP_GIVE_REACH);
    T_NULL(G_InventoryItem(f.hero, 0));
    T_EQ(dip_gold(&f), 87);
    reset_entities();
}

/* A timer can order a pawn before the entity pass of the same frame. */
TEST(wc3_pawn_approach, order_frame_has_no_elapsed_walk) {
    dipFix_t f;
    dip_setup(&f, 250, 175, 0, 0);
    level.time = 1000;
    f.hero->facing = M_PI;
    T_ASSERT(G_OrderPawnItem(f.hero, f.item, f.shop));
    G_RunEntities();
    T_FEQ(f.hero->s.origin2.x, 250, 0.01f);
    T_ASSERT(G_InventoryItem(f.hero, 0) == f.item);
    T_EQ(dip_gold(&f), 0);
    level.time += FRAMETIME;
    G_RunEntities();
    T_NULL(G_InventoryItem(f.hero, 0));
    T_EQ(dip_gold(&f), 87);
    reset_entities();
}
#endif
