#ifdef BZ_TESTS
#include "t_drop_item_pawn.h"

/* The ordinary pawn callbacks in drop-item-pawn.j are within one movement update of reach,
 * including the further south-west walker after it gets around the nearer Hero (#2259). */
static void pawn_stop(float angle, float start) {
    dipFix_t f;
    dip_setup(&f, start, 175, 0, 0);
    level.time = 1000;
    f.hero->unitinfo.MoveSpeed = 290;
    f.hero->s.origin2 = MAKE(vec2_t, -start * cosf(angle), -start * sinf(angle));
    f.hero->facing = M_PI / 2;
    gi.LinkEntity(f.hero);
    T_ASSERT(G_OrderPawnItem(f.hero, f.item, f.shop));
    for (int i = 0; i < DIP_FRAMES && G_InventoryItem(f.hero, 0); i++) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
    T_EQ(dip_gold(&f), 87);
    float const dist = Vector2_distance(&f.hero->s.origin2, &f.shop->s.origin2);
    T_ASSERT(dist <= DIP_GIVE_REACH);
    T_ASSERT(dist > DIP_GIVE_REACH - 290 * 0.03f);
    reset_entities();
}

TEST(wc3_pawn_stop, west) { pawn_stop(0, 400); }
TEST(wc3_pawn_stop, south_west) { pawn_stop(M_PI / 4, 407); }
#endif
