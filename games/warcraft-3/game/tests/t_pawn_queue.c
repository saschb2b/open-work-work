#ifdef BZ_TESTS
#include "t_drop_item_pawn.h"
#include "../core/g_footprint.h"

static edict_t *pq_walker(float x, float y) {
    edict_t *unit = make_combat_unit(MAKEFOURCC('h','f','o','o'), 100, x, y);
    unit->collision = 32;
    unit->s.model = 1;
    unit->movetype = MOVETYPE_STEP;
    gi.LinkEntity(unit);
    return unit;
}

/* #2259. Retail's follower advances less than one stride before the first
 * sale, then skirts the three held rows on the way to the merchant. */
TEST(wc3_pawn_queue, passes_outside_the_first_seller) {
    dipFix_t f;
    dip_setup(&f, -272, 175, 0, 0);
    level.time = 1000;
    f.hero->s.origin2.y = -304;
    f.hero->unitinfo.MoveSpeed = 290;
    f.hero->facing = M_PI / 2;
    gi.LinkEntity(f.hero);
    edict_t *first = pq_walker(-216, -216);
    first->data.UnitAbilities = f.hero->data.UnitAbilities;
    first->unitinfo = f.hero->unitinfo;
    first->think = monster_think;
    first->facing = M_PI / 2;
    edict_t *item = alloc_test_unit(f.item->class_id, -216, -216);
    SP_SpawnItem(item);
    item->data.ItemData = &f.data;
    G_AddItemToSlot(first, item, 0);
    T_ASSERT(G_OrderPawnItem(first, item, f.shop));
    T_ASSERT(G_OrderPawnItem(f.hero, f.item, f.shop));
    vec2_t const start = f.hero->s.origin2;
    for (int i = 0; i < DIP_FRAMES && G_InventoryItem(f.hero, 0); i++) {
        level.time += FRAMETIME;
        G_RunEntities();
        if (G_InventoryItem(first, 0)) {
            T_ASSERT(Vector2_distance(&start, &f.hero->s.origin2) < unit_movedistance(f.hero));
            continue;
        }
        box2_t const held = G_FootprintBox(&first->s.origin2, first->collision);
        box2_t const box = G_FootprintBox(&f.hero->s.origin2, f.hero->collision);
        T_ASSERT(!Box2_intersects(&box, &held));
    }
    T_EQ(dip_gold(&f), 174);
    reset_entities();
}

/* #1775. Translate the Tavern replay by (-1280,1152). The old approach
 * crossed the south-east corner of the newly hired Hero's square. */
TEST(wc3_pawn_queue, chase_skirts_the_hired_hero) {
    reset_entities();
    setup_test_world();
    edict_t *buyer = pq_walker(304, 48);
    buyer->collision = 31;
    buyer->unitinfo.MoveSpeed = 270;
    pq_walker(16, -16);
    edict_t *goal = pq_walker(86, -60);
    goal->s.player = 1;
    goal->targtype = TARG_GROUND;
    buyer->unit_state->attack1.type = ATK_NORMAL;
    buyer->unit_state->attack1.weapon = WPN_NORMAL;
    buyer->unit_state->attack1.range = 90;
    buyer->unit_state->attack1.targetsAllowed = WC3_TARGET_FLAG_GROUND;
    buyer->unit_state->attack1.damageBase = 10;
    order_attack(buyer, goal);
    T_ASSERT(buyer->goalentity == goal);
    T_ASSERT(M_ChaseCrowded(buyer, goal));
    goal->s.origin2 = MAKE(vec2_t, 131, -67);
    T_ASSERT(!M_ChaseCrowded(buyer, goal));
    reset_entities();
}
#endif
