#ifdef BZ_TESTS

/* The four item reaches of Units\MiscGame.txt ("// Hero Inventory Items"; 1.29.2: DropItemRange=100,
 * GiveItemRange=150, PickupItemRange=150, PawnItemRange=300). A sale to a shop was gated on GiveItemRange and failed
 * from outside it instead of walking over, a point drop was released from a hardcoded 150, and a pickup ignored
 * PickupItemRange. Each test gives the key under test a value no other key or constant has. */

#include "../g_local.h"
#include "shared/test.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void reset_entities(void);
void setup_test_world(void);

#define IR_MISC(drop, give, pickup, pawn) "[Misc]\nDropItemRange=" drop "\nGiveItemRange=" give "\nPickupItemRange=" pickup "\nPawnItemRange=" pawn "\nPawnItemRate=0.50\n"
#define IR_STOCK IR_MISC("100", "150", "150", "300")
#define IR_RADII 48.0f // world units; the hero's collision 16 plus the shop's 32, which every unit reach adds
#define IR_AWAY 500.0f // world units; where the carrier stands in the drop, give and pickup cases: clear of the shop, with room to walk toward it
#define IR_FRAMES 300 // frames; three times what the longest walk here (400 units at 270 a second) takes

/* A pawn shop at the origin, a Hero of player 0 east of it carrying a Potion of Restoration, and the Misc values. */
typedef struct {
    edict_t *clent, *hero, *shop, *item;
    stbIniCache_t misc;
    void (*write)(pfWriteType_t, void const *);
    void (*unicast)(edict_t *);
    int32_t price;
    UnitBalance_t bal;
} irFix_t;

static void ir_noop_write(pfWriteType_t type, void const *value) { (void)type; (void)value; }
static void ir_noop_unicast(edict_t *ent) { (void)ent; }

static void ir_setup(irFix_t *f, cstring_t misc, float hero_x) {
    static UnitProfile_t wares = { .sellItems = "spro" };
    static UnitAbilities_t pawnshop = { .abilList = "Apit", .heroAbilList = "" }, pack = { .abilList = "AInv", .heroAbilList = "" };
    reset_entities(); setup_test_world();
    f->misc = game.config.misc; f->write = gi.Write; f->unicast = gi.unicast;
    game.config.misc = (stbIniCache_t){0};
    Stb_IniCacheLoadBuffer(&game.config.misc, misc);
    gi.Write = ir_noop_write; gi.unicast = ir_noop_unicast;
    f->clent = &g_edicts[0];
    f->clent->client->ps.number = 0;
    f->clent->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 0;
    f->shop = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    f->shop->data.UnitProfile = &wares; f->shop->data.UnitAbilities = &pawnshop;
    f->shop->s.player = PLAYER_NEUTRAL_PASSIVE; f->shop->collision = 32.0f; f->shop->spawn_time = G_Time();
    f->bal = *f->shop->data.UnitBalance; f->bal.collision = 32.0f; f->shop->data.UnitBalance = &f->bal; /* ucol, which a sale's walk reaches */
    gi.LinkEntity(f->shop);
    /* A Footman with an inventory stands in for the Hero: the test world has no Hero info panel to refresh. */
    f->hero = alloc_test_unit(MAKEFOURCC('h','f','o','o'), hero_x, 0);
    f->hero->data.UnitAbilities = &pack;
    f->hero->s.model = 1; f->hero->s.player = 0; f->hero->movetype = MOVETYPE_STEP; f->hero->collision = 16.0f;
    f->hero->health.value = f->hero->health.max_value = 100.0f;
    f->hero->unitinfo.MoveSpeed = 270.0f; f->hero->unitinfo.TurnSpeed = 1.0f;
    f->hero->svflags |= SVF_MONSTER; f->hero->stand = unit_stand; f->hero->think = monster_think;
    unit_stand(f->hero);
    gi.LinkEntity(f->hero);
    f->item = alloc_test_unit(MAKEFOURCC('s','p','r','o'), hero_x, 0);
    SP_SpawnItem(f->item);
    G_AddItemToSlot(f->hero, f->item, 0);
    f->price = G_ItemData(MAKEFOURCC('s','p','r','o'))->goldcost;
}

static void ir_done(irFix_t *f) {
    Stb_IniCacheFree(&game.config.misc);
    game.config.misc = f->misc; gi.Write = f->write; gi.unicast = f->unicast;
}

static int32_t ir_gold(irFix_t const *f) { return f->clent->client->ps.stats[PLAYERSTATE_RESOURCE_GOLD]; }
static float ir_gap(irFix_t const *f) { return Vector2_distance(&f->hero->s.origin2, &f->shop->s.origin2); }

static bool ir_pawn(irFix_t *f) {
    return G_ShopPawnItem(&(shopPawnItemParams_t){ .clent = f->clent, .shop = f->shop, .carrier = f->hero, .item = f->item });
}

/* What the player does: right-click the inventory slot, then click the target. */
static void ir_drag_onto(irFix_t *f, edict_t *target) {
    char number[32];
    cstring_t drag[] = { "itemdrag", "0" }, select[] = { "select", number };
    snprintf(number, sizeof(number), "%u", target->s.number);
    G_SelectEntity(f->clent->client, f->hero);
    G_ClientCommand(f->clent, 2, drag);
    G_ClientCommand(f->clent, 2, select);
}

/* Runs the scheduler until the Hero no longer carries the item or `frames` have passed; returns the frames used. */
static uint32_t ir_run(irFix_t *f, uint32_t frames) {
    uint32_t frame;
    for (frame = 0; frame < frames && G_InventoryItem(f->hero, 0) == f->item; frame++) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
    return frame;
}

TEST(wc3_item_ranges, pawn_reaches_pawn_item_range_plus_radii) {
    irFix_t f;
    ir_setup(&f, IR_STOCK, 250.0f + IR_RADII);
    T_ASSERT(f.price > 0);
    T_ASSERT(ir_pawn(&f));
    T_NULL(G_InventoryItem(f.hero, 0));
    T_EQ(ir_gold(&f), (int32_t)floorf(f.price * 0.5f));
    ir_done(&f);
}

TEST(wc3_item_ranges, pawn_is_refused_beyond_pawn_item_range) {
    irFix_t f;
    ir_setup(&f, IR_STOCK, 301.0f + IR_RADII);
    T_ASSERT(!ir_pawn(&f));
    T_ASSERT(G_InventoryItem(f.hero, 0) == f.item);
    T_EQ(ir_gold(&f), 0);
    ir_done(&f);
}

/* A map's war3mapMisc.txt may move the reach either way; GiveItemRange has no say in it. */
TEST(wc3_item_ranges, pawn_range_is_the_authored_misc_value) {
    irFix_t f;
    ir_setup(&f, IR_MISC("100", "150", "150", "420"), 400.0f + IR_RADII);
    T_ASSERT(ir_pawn(&f));
    ir_done(&f);
    ir_setup(&f, IR_MISC("100", "150", "150", "90"), 120.0f + IR_RADII);
    T_ASSERT(!ir_pawn(&f));
    T_ASSERT(G_InventoryItem(f.hero, 0) == f.item);
    ir_done(&f);
}

/* Within the handoff reach the sale is made where the Hero stands. 1.29.2 walked a Hero in from 306, inside
 * PawnItemRange, and sold within GiveItemRange plus both radii (drop-item-pawn.j, #1715). */
TEST(wc3_item_ranges, sell_order_in_range_sells_at_once) {
    irFix_t f;
    ir_setup(&f, IR_STOCK, 140.0f + IR_RADII);
    f.hero->facing = M_PI; /* Aligned with the shop to the west (#2248). */
    ir_drag_onto(&f, f.shop);
    T_NULL(G_InventoryItem(f.hero, 0));
    T_EQ(ir_gold(&f), (int32_t)floorf(f.price * 0.5f));
    T_NULL(f.clent->client->menu.dragged_item);
    ir_done(&f);

    /* The same drag facing east releases the cursor immediately but keeps the item until the turn. */
    ir_setup(&f, IR_STOCK, 140.0f + IR_RADII);
    f.hero->facing = 0;
    ir_drag_onto(&f, f.shop);
    T_NULL(f.clent->client->menu.dragged_item);
    T_ASSERT(G_InventoryItem(f.hero, 0) == f.item);
    T_EQ(ir_gold(&f), 0);
    FOR_LOOP(i, 2) {
        level.time += FRAMETIME;
        G_RunEntities();
    }
    T_NULL(G_InventoryItem(f.hero, 0));
    T_EQ(ir_gold(&f), (int32_t)floorf(f.price * 0.5f));
    ir_done(&f);
}

/* From outside the reach the Hero walks over and sells the moment the shop is within GiveItemRange plus both radii:
 * from 350, inside PawnItemRange, too (#1715). */
TEST(wc3_item_ranges, sell_order_out_of_range_walks_to_the_shop_and_sells) {
    irFix_t f;
    uint32_t frames;
    ir_setup(&f, IR_STOCK, 350.0f + IR_RADII);
    ir_drag_onto(&f, f.shop);
    T_ASSERT(G_InventoryItem(f.hero, 0) == f.item);
    T_EQ(ir_gold(&f), 0);
    T_ASSERT(f.hero->goalentity == f.shop);
    T_NULL(f.clent->client->menu.dragged_item);
    frames = ir_run(&f, IR_FRAMES);
    T_ASSERT(frames < IR_FRAMES);
    T_NULL(G_InventoryItem(f.hero, 0));
    T_ASSERT(!f.item->inuse || G_IsDeferredFree(f.item));
    T_EQ(ir_gold(&f), (int32_t)floorf(f.price * 0.5f));
    T_ASSERT(ir_gap(&f) <= 150.0f + IR_RADII);
    T_ASSERT(ir_gap(&f) > 120.0f + IR_RADII); /* sold on entering the reach, not walked on to the shop */
    T_NULL(f.hero->goalentity);
    T_NULL(f.hero->orders->item_drop);
    T_STREQ(f.hero->currentmove->animation, "stand");
    ir_done(&f);
}

/* The sale is decided on arrival: an item that stopped being pawnable on the way is kept and the Hero stops. */
TEST(wc3_item_ranges, sell_order_revalidates_the_item_on_the_way) {
    irFix_t f;
    ir_setup(&f, IR_STOCK, 350.0f + IR_RADII);
    ir_drag_onto(&f, f.shop);
    T_ASSERT(f.hero->goalentity == f.shop);
    G_GetItem(f.item)->pawnable_set = true; G_GetItem(f.item)->pawnable = false;
    T_EQ(ir_run(&f, 5), 5);
    T_ASSERT(G_InventoryItem(f.hero, 0) == f.item);
    T_EQ(ir_gold(&f), 0);
    T_NULL(f.hero->goalentity);
    T_NULL(f.hero->orders->item_drop);
    ir_done(&f);
}

/* A new order replaces the sale: the Hero that was sent elsewhere does not sell when it later passes the shop. */
TEST(wc3_item_ranges, sell_order_is_dropped_by_a_stop) {
    irFix_t f;
    ir_setup(&f, IR_STOCK, 350.0f + IR_RADII);
    ir_drag_onto(&f, f.shop);
    T_ASSERT(f.hero->orders->item_drop == f.item);
    unit_stand(f.hero);
    f.hero->s.origin2.x = f.hero->s.origin.x = 100.0f + IR_RADII;
    T_EQ(ir_run(&f, 5), 5);
    T_ASSERT(G_InventoryItem(f.hero, 0) == f.item);
    T_EQ(ir_gold(&f), 0);
    ir_done(&f);
}

/* A Hero that cannot move sells only from where it stands. */
TEST(wc3_item_ranges, immobile_carrier_out_of_range_does_not_sell) {
    irFix_t f;
    ir_setup(&f, IR_STOCK, 350.0f + IR_RADII);
    f.hero->aiflags |= AI_IMMOBILE;
    ir_drag_onto(&f, f.shop);
    T_ASSERT(G_InventoryItem(f.hero, 0) == f.item);
    T_NULL(f.hero->goalentity);
    T_EQ(ir_run(&f, 5), 5);
    T_EQ(ir_gold(&f), 0);
    ir_done(&f);
}

TEST(wc3_item_ranges, point_drop_releases_within_drop_item_range) {
    irFix_t f;
    vec2_t near = { IR_AWAY - 99.0f, 0.0f }, mid = { IR_AWAY - 120.0f, 0.0f }, far = { IR_AWAY - 300.0f, 0.0f };
    ir_setup(&f, IR_STOCK, IR_AWAY);
    T_ASSERT(G_OrderDropItemAt(f.hero, f.item, &near));
    f.hero->currentmove->think(f.hero);
    T_ASSERT(G_GetItem(f.item)->in_world);
    T_FEQ(f.hero->s.origin2.x, IR_AWAY, 0.001f);
    ir_done(&f);

    /* 120 away was inside the old hardcoded 150: the Hero has to step closer first. */
    ir_setup(&f, IR_STOCK, IR_AWAY);
    T_ASSERT(G_OrderDropItemAt(f.hero, f.item, &mid));
    f.hero->currentmove->think(f.hero);
    T_ASSERT(G_InventoryItem(f.hero, 0) == f.item);
    T_ASSERT(f.hero->s.origin2.x < IR_AWAY);
    ir_done(&f);

    ir_setup(&f, IR_STOCK, IR_AWAY);
    T_ASSERT(G_OrderDropItemAt(f.hero, f.item, &far));
    T_ASSERT(ir_run(&f, IR_FRAMES) < IR_FRAMES);
    T_ASSERT(G_GetItem(f.item)->in_world);
    T_FEQ(f.item->s.origin2.x, far.x, 0.001f);
    T_ASSERT(Vector2_distance(&f.hero->s.origin2, &far) <= 100.0f);
    T_ASSERT(Vector2_distance(&f.hero->s.origin2, &far) > 50.0f); /* released on entering the range, not at the point */
    ir_done(&f);
}

TEST(wc3_item_ranges, drop_range_is_the_authored_misc_value) {
    irFix_t f;
    vec2_t point = { IR_AWAY - 200.0f, 0.0f };
    ir_setup(&f, IR_MISC("240", "150", "150", "300"), IR_AWAY);
    T_ASSERT(G_OrderDropItemAt(f.hero, f.item, &point));
    f.hero->currentmove->think(f.hero);
    T_ASSERT(G_GetItem(f.item)->in_world);
    ir_done(&f);
}

/* GiveItemRange still gates the handoff to another unit, and PickupItemRange the pickup from the ground. */
TEST(wc3_item_ranges, give_and_pickup_keep_their_own_misc_ranges) {
    static UnitAbilities_t pack = { .abilList = "AInv", .heroAbilList = "" };
    irFix_t f;
    edict_t *friend, *loot;
    ir_setup(&f, IR_MISC("100", "210", "60", "300"), IR_AWAY);
    friend = alloc_test_unit(MAKEFOURCC('H','p','a','l'), IR_AWAY - 200.0f - 32.0f, 0);
    friend->data.UnitAbilities = &pack;
    friend->s.player = 0; friend->collision = 16.0f; friend->health.value = friend->health.max_value = 100.0f;
    gi.LinkEntity(friend);
    T_ASSERT(G_OrderGiveItemTarget(f.hero, f.item, friend));
    f.hero->currentmove->think(f.hero);
    T_ASSERT(G_InventoryItem(friend, 0) == f.item);
    T_FEQ(f.hero->s.origin2.x, IR_AWAY, 0.001f);

    loot = alloc_test_unit(MAKEFOURCC('s','p','r','o'), IR_AWAY - 100.0f, 0);
    SP_SpawnItem(loot);
    gi.LinkEntity(loot);
    T_ASSERT(G_OrderPickupItem(f.hero, loot));
    f.hero->currentmove->think(f.hero);
    T_NULL(G_InventoryItem(f.hero, 0)); /* 100 away is outside this map's 60 */
    T_ASSERT(f.hero->s.origin2.x < IR_AWAY);
    ir_done(&f);
}

#endif
