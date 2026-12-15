#ifdef BZ_TESTS
#include "t_utils.h"
#include "../g_save.h"
#include "units/inventory_size.h"

enum {
    PRIORITY_BOT = 2,
    PRIORITY_FOE = 1,
    PRIORITY_SMALL = MAKEFOURCC('p','h','e','a'),
    PRIORITY_LARGE = MAKEFOURCC('p','g','h','e'),
    PRIORITY_RESTORE = MAKEFOURCC('p','r','e','s'),
};

static char const priority_abilities[] =
    "ID;PWXL;N;E\nB;X8;Y6;D0\n"
    "C;X1;Y1;K\"alias\"\nC;X2;K\"code\"\nC;X3;K\"targs1\"\nC;X4;K\"Cool1\"\n"
    "C;X5;K\"DataA1\"\nC;X6;K\"DataB1\"\nC;X7;K\"DataC1\"\nC;X8;K\"levels\"\n"
    "C;X1;Y2;K\"AInv\"\nC;X2;K\"AInv\"\nC;X3;K\"_\"\nC;X5;K6\nC;X7;K1\nC;X8;K1\n"
    "C;X1;Y3;K\"AIh1\"\nC;X2;K\"AIhe\"\nC;X3;K\"_\"\nC;X4;K20\nC;X5;K180\nC;X8;K1\n"
    "C;X1;Y4;K\"AIh2\"\nC;X2;K\"AIhe\"\nC;X3;K\"_\"\nC;X4;K20\nC;X5;K390\nC;X8;K1\n"
    "C;X1;Y5;K\"AIre\"\nC;X2;K\"AIre\"\nC;X3;K\"_\"\nC;X4;K40\nC;X5;K470\nC;X6;K190\nC;X8;K1\n"
    "C;X1;Y6;K\"AIh3\"\nC;X2;K\"AIhe\"\nC;X3;K\"_\"\nC;X4;K0\nC;X5;K180\nC;X8;K1\nE\n";

static ItemData_t const priority_small = {
    .id = PRIORITY_SMALL, .abilList = "AIh1", .cooldownID = "AIhe", .uses = 1, .usable = true, .perishable = true,
};
static ItemData_t const priority_large = {
    .id = PRIORITY_LARGE, .abilList = "AIh2", .cooldownID = "AIhe", .uses = 1, .usable = true, .perishable = true,
};
static ItemData_t const priority_restore = {
    .id = PRIORITY_RESTORE, .abilList = "AIre", .cooldownID = "AIre", .uses = 1, .usable = true, .perishable = true,
};
static ItemData_t const priority_charges = {
    .id = PRIORITY_SMALL, .abilList = "AIh3", .uses = 3, .usable = true, .perishable = true,
};
static ItemData_t const priority_inert = { .id = MAKEFOURCC('r','a','t','f') };
static UnitAbilities_t const priority_pack = { .abilList = "AInv" };

/* Fixture ability table and the rows it temporarily replaces. */
typedef struct {
    slkTestData_t *rows, *old;
} hitItemsFixture_t;

/* A seated computer runs the normal AI item policy against an enemy weapon. */
static hitItemsFixture_t priority_setup(void) {
    reset_entities();
    setup_test_world();
    mapInfo_t *map = (mapInfo_t *)level.mapinfo;
    map->fileFormat = 24;
    map->players[PRIORITY_BOT].playerType = kPlayerTypeComputer;
    map->players[PRIORITY_FOE].playerType = kPlayerTypeHuman;
    memset(level.alliances, 0, sizeof(level.alliances));
    level.time = 5000;
    game.clients[PRIORITY_BOT].ps.number = PRIORITY_BOT;
    hitItemsFixture_t fixture = { .rows = parse_slk_string(priority_abilities) };
    fixture.old = G_SetSLKRows("AbilityData", fixture.rows);
    T_ASSERT(G_BotStart(&game.clients[PRIORITY_BOT].ps, "test_idle.ai", BOT_MELEE));
    return fixture;
}

static void priority_done(hitItemsFixture_t fixture) {
    G_BotStop(PRIORITY_BOT);
    reset_entities();
    G_SetSLKRows("AbilityData", fixture.old);
    free_slk_rows(fixture.rows);
}

/* The Hero begins full so the fixture exercises hit-time choice with already carried items. */
static edict_t *priority_hero(float x) {
    static UnitBalance_t const balance = { .strength = 20 };
    edict_t *hero = make_combat_unit(MAKEFOURCC('H','p','a','l'), 1200, x, 0);
    hero->s.player = PRIORITY_BOT;
    hero->data.UnitAbilities = &priority_pack;
    hero->data.UnitBalance = &balance;
    hero->die = unit_die;
    return hero;
}

/* Build each item separately from pickup so creation order can be crossed with acquisition. */
static edict_t *priority_item(ItemData_t const *data) {
    edict_t *item = alloc_test_unit(data->id, 0, 0);
    item->targtype = TARG_ITEM;
    item->movetype = MOVETYPE_NONE;
    item->data.ItemData = data;
    item_t *state = G_AddItem(item);
    state->inventory_slot = -1;
    state->in_world = true;
    state->charges = (uint32_t)data->uses;
    gi.LinkEntity(item);
    return item;
}

/* Use the primary attack entry so the item decision runs before damage. */
static void priority_hit(edict_t *hero, float life) {
    edict_t *foe = make_combat_unit(MAKEFOURCC('h','f','o','o'), 1000, hero->s.origin2.x + 82, 0);
    foe->s.player = PRIORITY_FOE;
    hero->health.value = life;
    S_ResolveAttackHit(foe, hero, 11);
}

TEST(wc3_bot_hit_item_priority, newest_qualifying_pickup_wins_shared_cooldown) {
    hitItemsFixture_t const fixture = priority_setup();
    edict_t *hero = priority_hero(0);
    edict_t *small = priority_item(&priority_small), *large = priority_item(&priority_large);
    T_ASSERT(G_AddItemToSlot(hero, large, 0));
    T_ASSERT(G_AddItemToSlot(hero, small, 1));
    T_ASSERT(G_MoveItemInInventory(hero, large, 1));
    T_EQ(G_InventoryItem(hero, 0), small);
    T_EQ(G_InventoryItem(hero, 1), large);
    priority_hit(hero, 300);
    T_EQ(G_InventoryItem(hero, 0), NULL);
    T_EQ(G_InventoryItem(hero, 1), large);
    T_ASSERT(hero->health.value > 450 && hero->health.value < 500);
    priority_done(fixture);
}

/* Restoration first still leaves room for Healing. Healing first crosses Restoration's low-life boundary. */
TEST(wc3_bot_hit_item_priority, later_items_recheck_life_after_use) {
    hitItemsFixture_t const fixture = priority_setup();
    FOR_LOOP(heal_last, 2) {
        edict_t *hero = priority_hero(250.0f * heal_last);
        edict_t *small = priority_item(&priority_small), *resto = priority_item(&priority_restore);
        T_ASSERT(G_AddItemToSlot(hero, heal_last ? resto : small, heal_last ? 1 : 0));
        T_ASSERT(G_AddItemToSlot(hero, heal_last ? small : resto, heal_last ? 0 : 1));
        priority_hit(hero, 75);
        T_EQ(G_InventoryItem(hero, 0), NULL);
        T_EQ(G_InventoryItem(hero, 1), heal_last ? resto : NULL);
        T_ASSERT(heal_last ? hero->health.value < 300 : hero->health.value > 700);
    }
    priority_done(fixture);
}

TEST(wc3_bot_hit_item_priority, transfer_reacquisition_and_empty_slot_move) {
    hitItemsFixture_t const fixture = priority_setup();
    edict_t *hero = priority_hero(0), *donor = priority_hero(-300);
    edict_t *small = priority_item(&priority_small), *large = priority_item(&priority_large);
    T_EQ(G_SetUnitInventorySize(hero, MAX_INVENTORY), MAX_INVENTORY);
    T_ASSERT(G_AddItemToSlot(hero, large, 1));
    T_ASSERT(G_AddItemToSlot(donor, small, 0));
    T_ASSERT(G_TransferCarriedItem(hero, small));
    T_EQ(G_InventoryItem(donor, 0), NULL);
    T_ASSERT(G_DropItemAtScripted(hero, 1, &hero->s.origin2));
    T_ASSERT(G_AddItemToSlot(hero, large, MAX_INVENTORY - 1));
    T_ASSERT(G_DropItemAtScripted(hero, 0, &hero->s.origin2));
    T_ASSERT(G_AddItemToSlot(hero, small, 0));
    T_ASSERT(G_MoveItemInInventory(hero, small, MAX_INVENTORY - 2));
    T_EQ(G_InventoryItem(hero, 0), NULL);
    T_EQ(G_InventoryItem(hero, MAX_INVENTORY - 2), small);
    T_EQ(G_InventoryItem(hero, MAX_INVENTORY - 1), large);
    FOR_LOOP(slot, MAX_INVENTORY - 2) T_ASSERT(G_AddItemToSlot(hero, priority_item(&priority_inert), slot));
    priority_hit(hero, 300);
    T_EQ(G_InventoryItem(hero, MAX_INVENTORY - 2), NULL);
    T_EQ(G_InventoryItem(hero, MAX_INVENTORY - 1), large);
    priority_done(fixture);
}

TEST(wc3_bot_hit_item_priority, transferred_item_joins_the_receiving_packs_order) {
    hitItemsFixture_t const fixture = priority_setup();
    edict_t *hero = priority_hero(0), *donor = priority_hero(-300);
    edict_t *small = priority_item(&priority_small), *large = priority_item(&priority_large);
    T_ASSERT(G_AddItemToSlot(donor, small, 0));
    T_ASSERT(G_AddItemToSlot(hero, large, 1));
    T_ASSERT(G_TransferCarriedItem(hero, small));
    T_EQ(G_InventoryItem(donor, 0), NULL);
    T_EQ(G_InventoryItem(hero, 0), small);
    priority_hit(hero, 300);
    T_EQ(G_InventoryItem(hero, 0), NULL);
    T_EQ(G_InventoryItem(hero, 1), large);
    priority_done(fixture);
}

TEST(wc3_bot_hit_item_priority, each_live_handle_is_attempted_once_per_hit) {
    hitItemsFixture_t const fixture = priority_setup();
    edict_t *hero = priority_hero(0);
    edict_t *charges = priority_item(&priority_charges), *removed = priority_item(&priority_small);
    T_ASSERT(G_AddItemToSlot(hero, charges, 0));
    T_ASSERT(G_AddItemToSlot(hero, removed, 1));
    G_RemoveItem(removed);
    priority_hit(hero, 300);
    T_EQ(G_InventoryItem(hero, 0), charges);
    T_EQ(G_InventoryItem(hero, 1), NULL);
    T_EQ(G_ItemCharges(charges), 2);
    T_ASSERT(hero->health.value > 450 && hero->health.value < 500);
    priority_done(fixture);
}

/* The saved inventory has the older potion in slot 1. Its counterpart changes rank after the checkpoint. */
void priority_checkpoint(bool restart, bool active) {
    hitItemsFixture_t const fixture = priority_setup();
    cstring_t const path = Test_TempPath("wc3-item-pickup-priority.sav");
    edict_t *hero = priority_hero(0);
    uint32_t const index = hero->s.number;
    edict_t *small = priority_item(&priority_small), *large = priority_item(&priority_large);
    T_ASSERT(G_AddItemToSlot(hero, large, 1));
    T_ASSERT(G_AddItemToSlot(hero, small, 0));
    if (!active) G_BotStop(PRIORITY_BOT);
    G_BotRunFrame();
    bool const saved = WriteGame(path);
    T_ASSERT(saved);
    T_ASSERT(G_DropItemAtScripted(hero, 1, &hero->s.origin2));
    T_ASSERT(G_AddItemToSlot(hero, large, 1));
    G_BotShutdown();
    bool const loaded = saved && ReadGame(path);
    T_ASSERT(loaded);
    if (loaded) {
        hero = g_edicts + index;
        small = G_InventoryItem(hero, 0);
        large = G_InventoryItem(hero, 1);
        T_ASSERT(small && small->class_id == PRIORITY_SMALL && large && large->class_id == PRIORITY_LARGE);
        if (small && large) {
            /* Fixture item data is not part of the save. */
            small->data.ItemData = &priority_small;
            large->data.ItemData = &priority_large;
            hero->data.UnitAbilities = &priority_pack;
            if (restart) {
                G_BotStop(PRIORITY_BOT);
                T_ASSERT(G_BotStart(&game.clients[PRIORITY_BOT].ps, "test_idle.ai", BOT_MELEE));
            }
            priority_hit(hero, 300);
            T_EQ(G_InventoryItem(hero, 0), active ? NULL : small);
            T_EQ(G_InventoryItem(hero, 1), large);
        }
    }
    remove(path);
    priority_done(fixture);
}

TEST(wc3_bot_hit_item_priority, checkpoint_preserves_order_for_a_restarted_ai) {
    priority_checkpoint(true, true);
}
#endif
