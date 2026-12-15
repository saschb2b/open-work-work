#ifdef BZ_TESTS
#include "t_utils.h"

static char const jass_drop_slot_items[] =
    "ID;PWXL;N;EBB;Y3;X4\n"
    "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"droppable\"\nC;Y1;X4;K\"uses\"\n"
    "C;Y2;X1;K\"ratc\"\nC;Y2;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;Y2;X3;K1\nC;Y2;X4;K0\n"
    "C;Y3;X1;K\"pman\"\nC;Y3;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\nC;Y3;X3;K1\nC;Y3;X4;K1\nE\n";

static char const jass_drop_slot_abilities[] =
    "ID;PWXL;N;EBB;Y2;X6\n"
    "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataA1\"\n"
    "C;Y1;X4;K\"DataC1\"\nC;Y1;X5;K\"DataD1\"\nC;Y1;X6;K\"DataE1\"\n"
    "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X3;K6\nC;Y2;X4;K1\nC;Y2;X5;K1\nC;Y2;X6;K1\nE\n";

static char const jass_drop_slot_script[] =
    "globals\n"
    "    unit hero = null\n"
    "    unit other = null\n"
    "    item claws = null\n"
    "    item potion = null\n"
    "    item otherClaws = null\n"
    "    item ground = null\n"
    "    integer events = 0\n"
    "endglobals\n"
    "function main takes nothing returns nothing\n"
    "    set hero = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
    "    set other = CreateUnit(Player(0), 'Hpal', 256.0, 0.0, 0.0)\n"
    "    set claws = UnitAddItemById(hero, 'ratc')\n"
    "    set potion = UnitAddItemById(hero, 'pman')\n"
    "    set otherClaws = UnitAddItemById(other, 'ratc')\n"
    "    set ground = CreateItem('pman', 512.0, 0.0)\n"
    "    call BJassAssert(claws != null and potion != null and otherClaws != null and ground != null, \"fixture items exist\")\n"
    "endfunction\n"
    "function CountSlotEvent takes nothing returns nothing\n"
    "    set events = events + 1\n"
    "endfunction\n"
    "function CheckSlots takes nothing returns nothing\n"
    "    call BJassAssert(UnitItemInSlot(hero, 0) == claws and UnitItemInSlot(hero, 5) == potion, \"both items stay in their moved slots\")\n"
    "    call BJassAssert(UnitItemInSlot(hero, 1) == null and UnitItemInSlot(hero, 2) == null, \"slots one and two stay empty\")\n"
    "    call BJassAssert(UnitItemInSlot(hero, 3) == null and UnitItemInSlot(hero, 4) == null, \"slots three and four stay empty\")\n"
    "    call BJassAssert(UnitItemInSlot(other, 0) == otherClaws and not IsItemOwned(ground), \"other carrier and ground item unchanged\")\n"
    "    call BJassAssert(UnitHasItem(hero, claws) and UnitHasItem(hero, potion), \"the same hero still carries both handles\")\n"
    "    call BJassAssert(GetItemCharges(potion) == 3, \"item charge retained\")\n"
    "    call BJassAssert(GetUnitCurrentOrder(hero) == 0 and events == 0, \"no order or item event\")\n"
    "endfunction\n"
    "function Rearrange takes nothing returns nothing\n"
    "    local trigger t = CreateTrigger()\n"
    "    call TriggerRegisterUnitEvent(t, hero, EVENT_UNIT_PICKUP_ITEM)\n"
    "    call TriggerRegisterUnitEvent(t, hero, EVENT_UNIT_DROP_ITEM)\n"
    "    call TriggerRegisterUnitEvent(t, hero, EVENT_UNIT_ISSUED_ORDER)\n"
    "    call TriggerRegisterUnitEvent(t, hero, EVENT_UNIT_ISSUED_POINT_ORDER)\n"
    "    call TriggerRegisterUnitEvent(t, hero, EVENT_UNIT_ISSUED_TARGET_ORDER)\n"
    "    call TriggerAddAction(t, function CountSlotEvent)\n"
    "    call SetItemCharges(potion, 3)\n"
    "    call BJassAssert(UnitItemInSlot(hero, 0) == claws and UnitItemInSlot(hero, 1) == potion, \"initial slots\")\n"
    "    call BJassAssert(UnitDropItemSlot(hero, claws, 5), \"move to an empty slot\")\n"
    "    call BJassAssert(UnitItemInSlot(hero, 0) == null and UnitItemInSlot(hero, 5) == claws, \"empty slot move is immediate\")\n"
    "    call BJassAssert(UnitDropItemSlot(hero, claws, 1), \"move to an occupied slot\")\n"
    "    call BJassAssert(UnitItemInSlot(hero, 1) == claws and UnitItemInSlot(hero, 5) == potion, \"both slot pointers swap\")\n"
    "    call BJassAssert(UnitDropItemSlot(hero, claws, 1), \"same slot succeeds\")\n"
    "    call SetItemDroppable(claws, false)\n"
    "    call BJassAssert(UnitDropItemSlot(hero, claws, 0), \"an undroppable item still moves between slots\")\n"
    "    call BJassAssert(not UnitDropItemSlot(hero, claws, -1) and not UnitDropItemSlot(hero, claws, 6), \"invalid slot indices fail\")\n"
    "    call BJassAssert(not UnitDropItemSlot(hero, otherClaws, 2), \"foreign carrier rejected\")\n"
    "    call BJassAssert(not UnitDropItemSlot(hero, ground, 2), \"ground item rejected\")\n"
    "    call BJassAssert(not UnitDropItemSlot(hero, null, 2), \"null item rejected\")\n"
    "    call CheckSlots()\n"
    "    call BJassAssert(OwwSetUnitInventorySize(hero, 8) == 8, \"a custom map can extend the inventory\")\n"
    "    call BJassAssert(UnitDropItemSlot(hero, potion, 7) and UnitItemInSlot(hero, 7) == potion, \"extra slots accept a move\")\n"
    "    call BJassAssert(UnitDropItemSlot(hero, potion, 5) and UnitItemInSlot(hero, 7) == null, \"also moves out of an extra slot\")\n"
    "endfunction\n";

TEST(wc3_jass_drop_item_slot, rearranges_inventory_without_dropping_or_reacquiring_items) {
    setup_test_world();
    slkTestData_t *items = parse_slk_string(jass_drop_slot_items);
    slkTestData_t *abilities = parse_slk_string(jass_drop_slot_abilities);
    slkTestData_t *previous_items = G_SetSLKRows("ItemData", items);
    slkTestData_t *previous_abilities = G_SetSLKRows("AbilityData", abilities);
    bool const loaded = run_test_jass_reforged(jass_drop_slot_script);
    T_ASSERT(loaded);
    if (loaded) {
        G_RunEventsNow();
        jass_callbyname(level.vm, "Rearrange", false);
        if (!jass_rterror_pending(level.vm)) {
            G_RunEventsNow();
            jass_callbyname(level.vm, "CheckSlots", false);
            edict_t *hero = NULL;
            FILTER_EDICTS(ent, ent->inuse && ent->class_id == MAKEFOURCC('H','p','a','l')) {
                if (ent->s.origin2.x == 0.0f) hero = ent;
            }
            item_t *claws = G_ItemState(G_InventoryItem(hero, 0));
            item_t *potion = G_ItemState(G_InventoryItem(hero, 5));
            T_NOT_NULL(claws);
            T_NOT_NULL(potion);
            if (claws && potion) {
                T_EQ(claws->inventory_slot, 0);
                T_EQ(potion->inventory_slot, 5);
                T_ASSERT(!G_ItemDroppable(G_InventoryItem(hero, 0)));
            }
        }
    }
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    G_SetSLKRows("ItemData", previous_items);
    G_SetSLKRows("AbilityData", previous_abilities);
    free_slk_rows(items);
    free_slk_rows(abilities);
}
#endif
