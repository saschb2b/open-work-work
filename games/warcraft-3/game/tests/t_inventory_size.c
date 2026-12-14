/*
 * t_inventory_size.c — a custom map's inventories past six slots (issue #2141). OwwSetUnitInventorySize, a
 * beyond-retail native, gives one unit up to MAX_INVENTORY slots; melee maps refuse it and every unit that is not
 * given a size keeps its inventory ability's capacity, never more than retail's six.
 */
#ifdef BZ_TESTS

#include "t_utils.h"
#include "../units/inventory_size.h"

bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

static uint32_t invsz_buttons; /* inventory buttons the panel wrote, as a bit per slot */

/* The map the test plays: a custom map unless melee is asked for. */
static void invsz_world(bool melee) {
    setup_test_world();
    ((mapInfo_t *)level.mapinfo)->flags = melee ? melee_map : 0;
}

static void invsz_write(pfWriteType_t type, void const *value) {
    uiFrame_t const *frame = value;
    unsigned slot;

    if (type != PF_UIFRAME || !frame || frame->flags.type != FT_COMMANDBUTTON || !frame->onclick) return;
    if (sscanf(frame->onclick, "inventory %u", &slot) == 1 && slot < 32) invsz_buttons |= 1u << slot;
}

static void invsz_unicast(edict_t *viewer) { (void)viewer; }

/* The inventory buttons the HUD writes for the unit the player has selected. */
static uint32_t invsz_panel(edict_t *unit) {
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    edict_t *player = &g_edicts[0];

    G_SelectEntity(player->client, unit);
    invsz_buttons = 0;
    gi.Write = invsz_write; gi.unicast = invsz_unicast;
    G_RefreshInventoryLayer(player);
    gi.Write = old_write; gi.unicast = old_unicast;
    return invsz_buttons;
}

/* A map that never calls the native keeps retail's six, even for an inventory ability authored with nine (H009). */
TEST(wc3_inventory_size, unmodified_custom_map_keeps_six_slots) {
    invsz_world(false);
    T_EQ(G_InventoryCapacity(alloc_test_unit(MAKEFOURCC('H','p','a','l'), 0, 0)), 6);
    T_EQ(G_InventoryCapacity(alloc_test_unit(MAKEFOURCC('H','0','0','9'), 0, 0)), 6);
    T_EQ(G_InventoryCapacity(alloc_test_unit(MAKEFOURCC('H','0','0','1'), 0, 0)), 2);
}

/* An eight-slot Hero picks items into slots 7 and 8 (indices 6 and 7), the natives see them there, and slot 8
 * gives its item back. */
TEST(wc3_inventory_size, eight_slot_hero_uses_slots_seven_and_eight) {
    invsz_world(false);
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(0), 'Hpal', 0, 0, 0)\n"
        "  local integer i = 0\n"
        "  call BJassAssert(OwwSetUnitInventorySize(u, 8) == 8, \"size taken\")\n"
        "  call BJassAssert(UnitInventorySize(u) == 8, \"UnitInventorySize\")\n"
        "  loop\n"
        "    exitwhen i == 7\n"
        "    call BJassAssert(UnitAddItemById(u, 'ratf') != null, \"pick up \" + I2S(i))\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "  call BJassAssert(UnitItemInSlot(u, 6) != null, \"slot 7 holds the seventh item\")\n"
        "  call BJassAssert(UnitAddItemToSlotById(u, 'rde2', 7), \"slot 8 takes an item\")\n"
        "  call BJassAssert(GetItemTypeId(UnitItemInSlot(u, 7)) == 'rde2', \"slot 8 item\")\n"
        "  call BJassAssert(UnitAddItemById(u, 'ratf') == null, \"a ninth item finds no slot\")\n"
        "  call BJassAssert(UnitItemInSlot(u, 8) == null, \"no slot 9\")\n"
        "  call BJassAssert(UnitRemoveItemFromSlot(u, 7) != null, \"slot 8 drops its item\")\n"
        "  call BJassAssert(UnitItemInSlot(u, 7) == null, \"slot 8 empty again\")\n"
        "endfunction\n"));
}

/* A click on slot 7's button (the HUD's `inventory 6`) drinks the potion there: 1.29.2's row shapes, a non-stock
 * heal of 180. */
TEST(wc3_inventory_size, slot_seven_potion_is_used_from_the_panel) {
    static char const slk[] =
        "ID;PWXL;N;EBB;Y3;X7\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"levels\"\nC;Y1;X4;K\"targs1\"\nC;Y1;X5;K\"DataA1\"\n"
        "C;Y1;X6;K\"DataC1\"\nC;Y1;X7;K\"DataD1\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X3;K1\nC;Y2;X4;K\"_\"\nC;Y2;X5;K6\nC;Y2;X6;K1\nC;Y2;X7;K1\n"
        "C;Y3;X1;K\"AIh1\"\nC;Y3;X2;K\"AIhe\"\nC;Y3;X3;K1\nC;Y3;X4;K\"_\"\nC;Y3;X5;K180\nE\n";
    static ItemData_t heal = { .abilList = "AIh1", .cooldownID = "AIhe", .uses = 2, .usable = true, .perishable = true };
    slkTestData_t *rows = parse_slk_string(slk), *old = G_SetSLKRows("AbilityData", rows);
    cstring_t click[] = { "inventory", "6" };
    edict_t *player, *hero, *potion;

    invsz_world(false);
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    player = &g_edicts[0]; player->client->ps.number = 0;
    hero = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 0, 0);
    hero->s.player = 0; hero->spawn_time = level.time; hero->svflags |= SVF_MONSTER; /* a live unit a potion heals */
    hero->health.max_value = 1000; hero->health.value = 100;
    G_InitUnitOrders(hero);
    T_EQ(G_SetUnitInventorySize(hero, 8), 8);
    potion = alloc_test_unit(MAKEFOURCC('p','h','e','a'), 0, 0);
    potion->s.model = 1; potion->movetype = MOVETYPE_NONE; potion->targtype = TARG_ITEM;
    G_AddItem(potion);
    potion->data.ItemData = &heal;
    G_GetItem(potion)->inventory_slot = -1; G_GetItem(potion)->in_world = true; G_GetItem(potion)->charges = 2;
    gi.LinkEntity(potion);
    T_ASSERT(G_AddItemToSlot(hero, potion, 6));
    G_SelectEntity(player->client, hero);
    G_ClientCommand(player, 2, click);
    T_FEQ(hero->health.value, 280.0f, 0.01f);
    T_EQ(G_ItemCharges(potion), 1);
    T_ASSERT(G_InventoryItem(hero, 6) == potion);
    G_SetSLKRows("AbilityData", old);
    free_slk_rows(rows);
}

/* The native is the map's opt-in; a melee map refuses it and keeps six. */
TEST(wc3_inventory_size, melee_map_refuses_the_native) {
    invsz_world(true);
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(0), 'Hpal', 0, 0, 0)\n"
        "  call BJassAssert(OwwSetUnitInventorySize(u, 8) == 6, \"melee keeps six\")\n"
        "  call BJassAssert(UnitInventorySize(u) == 6, \"UnitInventorySize\")\n"
        "  call BJassAssert(not UnitAddItemToSlotById(u, 'ratf', 6), \"no slot 7\")\n"
        "endfunction\n"));
}

/* Twelve is the most; 0 hands the size back to the inventory ability; a unit without an inventory gets none. */
TEST(wc3_inventory_size, size_is_clamped_and_needs_an_inventory) {
    invsz_world(false);
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(0), 'Hpal', 0, 0, 0)\n"
        "  local unit p = CreateUnit(Player(0), 'hpea', 0, 0, 0)\n"
        "  call BJassAssert(OwwSetUnitInventorySize(u, 20) == 12, \"twelve at most\")\n"
        "  call BJassAssert(OwwSetUnitInventorySize(u, 0) == 6, \"0 is the ability's capacity\")\n"
        "  call BJassAssert(OwwSetUnitInventorySize(u, 3) == 3, \"fewer than six\")\n"
        "  call BJassAssert(OwwSetUnitInventorySize(p, 8) == 0, \"a peasant carries nothing\")\n"
        "  call BJassAssert(UnitInventorySize(p) == 0, \"peasant UnitInventorySize\")\n"
        "endfunction\n"));
}

/* A smaller size drops what the lost slots held at the unit's feet instead of keeping it out of reach. */
TEST(wc3_inventory_size, shrinking_drops_items_past_the_new_size) {
    invsz_world(false);
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(0), 'Hpal', 0, 0, 0)\n"
        "  local item it\n"
        "  call OwwSetUnitInventorySize(u, 8)\n"
        "  call UnitAddItemToSlotById(u, 'ratf', 7)\n"
        "  set it = UnitItemInSlot(u, 7)\n"
        "  call BJassAssert(it != null, \"slot 8 holds an item\")\n"
        "  call BJassAssert(OwwSetUnitInventorySize(u, 6) == 6, \"back to six\")\n"
        "  call BJassAssert(not UnitHasItem(u, it), \"slot 8's item left the unit\")\n"
        "  call BJassAssert(not IsItemOwned(it), \"and lies on the ground\")\n"
        "endfunction\n"));
}

/* The size and the item in slot 8 come back from a save. */
TEST(wc3_inventory_size, size_and_slot_eight_round_trip) {
    cstring_t filename = Test_TempPath("wc3-inventory-size-save.bin");
    edict_t *hero, *item;
    uint32_t index;

    invsz_world(false);
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(0), 'Hpal', 0, 0, 0)\n"
        "  call OwwSetUnitInventorySize(u, 8)\n"
        "  call UnitAddItemToSlotById(u, 'rde2', 7)\n"
        "endfunction\n"));
    hero = NULL;
    FOR_LOOP(i, globals.num_edicts)
        if (g_edicts[i].inuse && g_edicts[i].class_id == MAKEFOURCC('H','p','a','l')) hero = g_edicts + i;
    T_NOT_NULL(hero);
    if (!hero) return;
    index = (uint32_t)(hero - g_edicts);
    T_ASSERT(WriteGame(filename));
    T_ASSERT(ReadGame(filename));
    hero = g_edicts + index; item = G_InventoryItem(hero, 7);
    T_EQ(G_InventoryCapacity(hero), 8);
    T_NOT_NULL(item);
    if (item) T_EQ(item->class_id, MAKEFOURCC('r','d','e','2'));
    remove(filename);
}

/* A game cache keeps retail's six slots: RestoreUnit gives back slot 1's item and a six-slot Hero, and slot 8's item
 * stays behind (logged). */
TEST(wc3_inventory_size, game_cache_keeps_the_first_six_slots) {
    invsz_world(false);
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local gamecache c = InitGameCache(\"oww-test-inventory-size-memory-only.w3v\")\n"
        "  local unit u = CreateUnit(Player(0), 'Hpal', 0, 0, 0)\n"
        "  call OwwSetUnitInventorySize(u, 8)\n"
        "  call UnitAddItemToSlotById(u, 'ratf', 0)\n"
        "  call UnitAddItemToSlotById(u, 'rde2', 7)\n"
        "  call FlushGameCache(c)\n"
        "  call BJassAssert(StoreUnit(c, \"m\", \"k\", u), \"StoreUnit\")\n"
        "  call RemoveUnit(u)\n"
        "  set u = RestoreUnit(c, \"m\", \"k\", Player(0), 0, 0, 0)\n"
        "  call BJassAssert(UnitInventorySize(u) == 6, \"restored with six\")\n"
        "  call BJassAssert(GetItemTypeId(UnitItemInSlot(u, 0)) == 'ratf', \"slot 1 restored\")\n"
        "  call BJassAssert(UnitItemInSlot(u, 7) == null, \"slot 8 not stored\")\n"
        "endfunction\n"));
}

/* The HUD writes a button for slots 7 and 8 of an eight-slot Hero, and none past six otherwise. */
TEST(wc3_inventory_size, panel_writes_buttons_for_every_slot) {
    edict_t *hero;

    invsz_world(false); UI_ResetHud();
    hero = alloc_test_unit(MAKEFOURCC('H','p','a','l'), 0, 0);
    T_EQ(G_SetUnitInventorySize(hero, 8), 8);
    FOR_LOOP(slot, 8) {
        edict_t *item = alloc_test_unit(MAKEFOURCC('r','a','t','f'), 0, 0);
        item->s.model = 1; item->movetype = MOVETYPE_NONE; item->targtype = TARG_ITEM;
        G_AddItem(item);
        G_GetItem(item)->inventory_slot = -1; G_GetItem(item)->in_world = true;
        gi.LinkEntity(item);
        T_ASSERT(G_AddItemToSlot(hero, item, slot));
    }
    T_EQ(invsz_panel(hero), 0xffu);
    T_EQ(G_SetUnitInventorySize(hero, 6), 6);
    T_EQ(invsz_panel(hero), 0x3fu);
}

/* Six or fewer slots keep the classic two-by-three bays; more lay out in three columns inside the same block, each
 * button square, apart from its neighbours and no smaller than 0.02 (about 36 pixels at 1080p). */
TEST(wc3_inventory_size, grid_fits_the_classic_block) {
    invSlotRect_t const first = HUD_InventorySlotRect(0, 6), last = HUD_InventorySlotRect(5, 6);

    T_FEQ(first.x, UI_BASE_WIDTH * 0.5f + 0.1315f - 0.0165f, 0.0001f);
    T_FEQ(first.y, UI_BASE_HEIGHT - 0.0971f - 0.0165f, 0.0001f);
    T_FEQ(first.size, 0.033f, 0.0001f);
    T_FEQ(last.x, first.x + 0.0394f, 0.0001f);
    T_FEQ(last.y, first.y + 2 * 0.0384f, 0.0001f);
    for (uint32_t cap = 7; cap <= MAX_INVENTORY; cap++) {
        FOR_LOOP(slot, cap) {
            invSlotRect_t const r = HUD_InventorySlotRect(slot, cap);
            T_ASSERT(r.size >= 0.02f);
            T_ASSERT(r.x >= first.x - 0.0001f && r.x + r.size <= last.x + last.size + 0.0001f);
            T_ASSERT(r.y >= first.y - 0.0001f && r.y + r.size <= last.y + last.size + 0.0001f);
            if (slot) {
                invSlotRect_t const prev = HUD_InventorySlotRect(slot - 1, cap);
                T_ASSERT(slot % 3 ? r.x >= prev.x + prev.size : r.y >= prev.y + prev.size);
            }
        }
    }
}

#endif
