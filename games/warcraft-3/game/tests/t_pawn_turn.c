#ifdef BZ_TESTS
#include "t_drop_item_pawn.h"

/* Lost Temple, Paladins within reach of a Merchant. The sale waits for the update after the turn. */
static void pawn_turn(float degrees, uint32_t frames) {
    dipFix_t f;
    dip_setup(&f, 210, 175, 0, 0);
    level.time = 1000;
    f.hero->facing = M_PI - DEG2RAD(degrees);
    f.hero->unitinfo.TurnSpeed = 0.6f;
    T_ASSERT(G_OrderPawnItem(f.hero, f.item, f.shop));
    FOR_LOOP(i, frames) {
        T_EQ(G_ScriptCurrentOrderId(f.hero), G_OrderId("dropitem"));
        T_ASSERT(G_InventoryItem(f.hero, 0) == f.item);
        T_EQ(dip_gold(&f), 0);
        level.time += FRAMETIME;
        G_RunEntities();
    }
    T_FEQ(f.hero->s.origin2.x, 210, 0.001f);
    T_FEQ(f.hero->s.origin2.y, 0, 0.001f);
    T_EQ(G_ScriptCurrentOrderId(f.hero), 0u);
    T_NULL(G_InventoryItem(f.hero, 0));
    T_EQ(dip_gold(&f), 87);
    reset_entities();
}

TEST(wc3_pawn_turn, facing_boundary) {
    pawn_turn(11.37f, 0);
    pawn_turn(11.49f, 1);
}

TEST(wc3_pawn_turn, in_place) {
    pawn_turn(45, 1);
    pawn_turn(90, 2);
    pawn_turn(180, 2);
}

TEST(wc3_pawn_turn, stop_keeps_the_item) {
    dipFix_t f;
    dip_setup(&f, 210, 175, 0, 0);
    f.hero->facing = 0;
    T_ASSERT(G_OrderPawnItem(f.hero, f.item, f.shop));
    order_stop(f.hero);
    FOR_LOOP(i, 3) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
    T_ASSERT(G_InventoryItem(f.hero, 0) == f.item);
    T_EQ(dip_gold(&f), 0);
    T_ASSERT(G_ScriptCurrentOrderId(f.hero) != G_OrderId("dropitem"));
    reset_entities();
}
#endif
