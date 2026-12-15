#ifdef BZ_TESTS
#include "t_drop_item_pawn.h"

/* Lost Temple's Goblin Merchant has an 8x8 no-walk core in a 12x12 path texture.
 * The Paladin's three-cell square touches it in the last cell before 192. */
static void pc_corner(float x, float y, bool touching) {
    dipFix_t f;
    dip_setup(&f, x, 175, 0, 0);
    level.time = 1000;
    pathTex_t *tex = gi.MemAlloc(sizeof(*tex) + 144 * sizeof(color32_t));
    tex->width = tex->height = 12;
    FOR_LOOP(i, 144) {
        bool const core = i % 12 >= 2 && i % 12 < 10 && i / 12 >= 2 && i / 12 < 10;
        tex->map[i] = MAKE(color32_t, 0, 0, core ? 255 : 0, 255);
    }
    f.shop->pathtex = tex;
    f.shop->collision = 128;
    f.hero->s.origin2.y = y;
    f.hero->facing = atan2f(-y, -x);
    f.hero->unitinfo.MoveSpeed = 290;
    gi.LinkEntity(f.hero);
    T_ASSERT(G_OrderPawnItem(f.hero, f.item, f.shop));
    G_RunEntities();
    T_EQ(dip_gold(&f), 0);
    level.time += FRAMETIME;
    G_RunEntities();
    if (touching) {
        T_FEQ(f.hero->s.origin2.x, x, 0.01f);
        T_FEQ(f.hero->s.origin2.y, y, 0.01f);
    } else {
        T_EQ(dip_gold(&f), 0);
        level.time += FRAMETIME;
        G_RunEntities();
        T_EQ((int)fabsf(f.hero->s.origin2.x), 185);
        T_EQ((int)fabsf(f.hero->s.origin2.y), 185);
        T_ASSERT(Vector2_len(&f.hero->s.origin2) > DIP_GIVE_REACH);
    }
    T_EQ(dip_gold(&f), 87);
    T_NULL(G_InventoryItem(f.hero, 0));
    f.shop->pathtex = NULL;
    gi.MemFree(tex);
    reset_entities();
}

TEST(wc3_pawn_corner, stationary) {
    pc_corner(-191, -155, true);
    pc_corner(191.75f, 191.75f, true);
}

TEST(wc3_pawn_corner, mirrored_approaches) {
    pc_corner(-216, -216, false);
    pc_corner(216, -216, false);
    pc_corner(-216, 216, false);
    pc_corner(216, 216, false);
}
#endif
