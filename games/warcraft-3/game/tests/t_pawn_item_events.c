#ifdef BZ_TESTS
#include "t_utils.h"

typedef struct {
    edict_t *hero, *shop, *first;
    ItemData_t item_data;
    UnitBalance_t shop_balance;
} pieFixture_t;

static void pie_setup(pieFixture_t *f, float distance, bool two_items) {
    static UnitProfile_t const wares = { .sellItems = "spro" };
    static UnitAbilities_t const pawnshop = { .abilList = "Apit" }, pack = { .abilList = "AInv" };
    reset_entities();
    setup_test_world();
    level.time = 100;
    game.clients[0].ps.number = 0;
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD] = 1000;
    f->shop = alloc_test_unit(MAKEFOURCC('h','p','e','a'), 0, 0);
    f->shop->data.UnitProfile = &wares;
    f->shop->data.UnitAbilities = &pawnshop;
    f->shop->s.player = PLAYER_NEUTRAL_PASSIVE;
    f->shop->svflags |= SVF_MONSTER;
    f->shop->spawn_time = G_Time();
    f->shop_balance = *f->shop->data.UnitBalance;
    f->shop_balance.collision = 50;
    f->shop->data.UnitBalance = &f->shop_balance;
    gi.LinkEntity(f->shop);
    f->hero = make_combat_unit(MAKEFOURCC('h','f','o','o'), 100, distance, 0);
    f->hero->data.UnitAbilities = &pack;
    f->hero->s.player = 0;
    f->hero->s.model = 1;
    f->hero->movetype = MOVETYPE_STEP;
    f->hero->think = monster_think;
    f->hero->unitinfo.MoveSpeed = 270;
    f->hero->unitinfo.TurnSpeed = 1;
    f->hero->collision = 32;
    f->hero->facing = M_PI;
    gi.LinkEntity(f->hero);
    f->first = alloc_test_unit(MAKEFOURCC('s','p','r','o'), distance, 0);
    SP_SpawnItem(f->first);
    f->item_data = *G_ItemData(f->first->class_id);
    f->item_data.goldcost = 100;
    f->item_data.lumbercost = 0;
    f->item_data.uses = 3;
    f->item_data.pawnable = true;
    f->first->data.ItemData = &f->item_data;
    G_GetItem(f->first)->charges = 1;
    G_AddItemToSlot(f->hero, f->first, 0);
    if (two_items) {
        edict_t *second = alloc_test_unit(f->first->class_id, distance, 0);
        SP_SpawnItem(second);
        second->data.ItemData = &f->item_data;
        G_GetItem(second)->charges = 2;
        G_AddItemToSlot(f->hero, second, 1);
    }
}

static char const pie_jass[] =
    "globals\n"
    "  unit hero = null\n"
    "  unit shop = null\n"
    "  item first = null\n"
    "  item second = null\n"
    "  integer sequence = 0\n"
    "  integer issued = 0\n"
    "  integer mode = 0\n"
    "endglobals\n"
    "function Gold takes nothing returns integer\n"
    "  return GetPlayerState(Player(0), PLAYER_STATE_RESOURCE_GOLD)\n"
    "endfunction\n"
    "function OnIssued takes nothing returns nothing\n"
    "  set issued = issued + 1\n"
    "endfunction\n"
    "function OnPawn takes nothing returns nothing\n"
    "  local item sold = GetSoldItem()\n"
    "  call BJassAssert(GetTriggerUnit() == hero and GetSellingUnit() == hero and GetBuyingUnit() == shop, \"pawn units\")\n"
    "  call BJassAssert(GetManipulatedItem() == null and sold != null and UnitHasItem(hero, sold), \"pawn item payload\")\n"
    "  call BJassAssert(GetSoldUnit() == null and GetManipulatingUnit() == hero, \"pawn has a shop and item but no sold unit\")\n"
    "  call BJassAssert(Gold() == 1000 and GetUnitCurrentOrder(hero) == OrderId(\"dropitem\"), \"pawn before payment\")\n"
    "  if GetTriggerEventId() == ConvertPlayerUnitEvent(280) then\n"
    "    set sequence = sequence * 10 + 1\n"
    "  else\n"
    "    set sequence = sequence * 10 + 2\n"
    "  endif\n"
    "endfunction\n"
    "function OnDrop takes nothing returns nothing\n"
    "  local item sold = GetManipulatedItem()\n"
    "  call BJassAssert(GetTriggerUnit() == hero and UnitHasItem(hero, sold), \"drop item still carried\")\n"
    "  call BJassAssert(GetItemCharges(sold) > 0 and GetSoldItem() == null and GetBuyingUnit() == null, \"drop item payload\")\n"
    "  if GetTriggerEventId() == ConvertPlayerUnitEvent(48) then\n"
    "    set sequence = sequence * 10 + 3\n"
    "    if sold == first and second != null then\n"
    "      call BJassAssert(not UnitDropItemTarget(hero, first, shop), \"same sale cannot pay twice\")\n"
    "      if mode == 2 then\n"
    "        call BJassAssert(not UnitDropItemTarget(hero, second, shop), \"removed nested item is not sold\")\n"
    "        call BJassAssert(sequence == 123123 and Gold() == 1000, \"invalid nested sale is unpaid\")\n"
    "      else\n"
    "        call BJassAssert(UnitDropItemTarget(hero, second, shop), \"nested sale accepted\")\n"
    "        call BJassAssert(sequence == 1231234 and Gold() == 1033, \"nested sale finishes inside callback\")\n"
    "      endif\n"
    "      call BJassAssert(GetManipulatedItem() == first and UnitHasItem(hero, first), \"outer context restored\")\n"
    "    endif\n"
    "    if mode == 1 or (mode == 2 and sold == second) then\n"
    "      call RemoveItem(sold)\n"
    "    endif\n"
    "  else\n"
    "    set sequence = sequence * 10 + 4\n"
    "  endif\n"
    "endfunction\n"
    "function Start takes nothing returns nothing\n"
    "  call BJassAssert(UnitDropItemTarget(hero, first, shop), \"accepted shop order\")\n"
    "endfunction\n"
    "function Immediate takes nothing returns nothing\n"
    "  call Start()\n"
    "  call BJassAssert(sequence == 12312344 and issued == 0, \"immediate callback order\")\n"
    "  call BJassAssert(UnitItemInSlot(hero, 0) == null and UnitItemInSlot(hero, 1) == null and Gold() == 1049, \"paid once per sold item\")\n"
    "  call BJassAssert(GetUnitCurrentOrder(hero) == 0, \"immediate order ended\")\n"
    "endfunction\n"
    "function Cancel takes nothing returns nothing\n"
    "  call BJassAssert(GetUnitCurrentOrder(hero) == OrderId(\"dropitem\") and sequence == 0, \"pending walk\")\n"
    "  call IssueImmediateOrder(hero, \"stop\")\n"
    "endfunction\n"
    "function RemoveDuringDrop takes nothing returns nothing\n"
    "  set mode = 1\n"
    "  call UnitDropItemTarget(hero, first, shop)\n"
    "endfunction\n"
    "function NestedRemoval takes nothing returns nothing\n"
    "  set mode = 2\n"
    "  call Start()\n"
    "  call BJassAssert(sequence == 1231234 and Gold() == 1016, \"only the outer sale was paid\")\n"
    "endfunction\n"
    "function CheckCanceled takes nothing returns nothing\n"
    "  call BJassAssert(sequence == 0 and issued == 1 and UnitHasItem(hero, first), \"Stop keeps item and emits only Stop\")\n"
    "  call BJassAssert(Gold() == 1000 and GetUnitCurrentOrder(hero) == 0, \"canceled walk unpaid and idle\")\n"
    "endfunction\n"
    "function CheckWalkSale takes nothing returns nothing\n"
    "  call BJassAssert(sequence == 1234 and issued == 0, \"walk emits item callbacks once and no order events\")\n"
    "  call BJassAssert(Gold() == 1016 and GetUnitCurrentOrder(hero) == 0, \"walk paid once and idle\")\n"
    "endfunction\n"
    "function main takes nothing returns nothing\n"
    "  local trigger pawn = CreateTrigger()\n"
    "  local trigger drop = CreateTrigger()\n"
    "  local trigger orders = CreateTrigger()\n"
    "  local group g = CreateGroup()\n"
    "  local unit u\n"
    "  call GroupEnumUnitsInRange(g, 0., 0., 1000., null)\n"
    "  loop\n"
    "    set u = FirstOfGroup(g)\n"
    "    exitwhen u == null\n"
    "    call GroupRemoveUnit(g, u)\n"
    "    if GetUnitTypeId(u) == 'hfoo' then\n"
    "      set hero = u\n"
    "    elseif GetUnitTypeId(u) == 'hpea' then\n"
    "      set shop = u\n"
    "    endif\n"
    "  endloop\n"
    "  call DestroyGroup(g)\n"
    "  call BJassAssert(hero != null and shop != null, \"sale fixture\")\n"
    "  set first = UnitItemInSlot(hero, 0)\n"
    "  set second = UnitItemInSlot(hero, 1)\n"
    "  call TriggerRegisterPlayerUnitEvent(pawn, Player(0), ConvertPlayerUnitEvent(280), null)\n"
    "  call TriggerRegisterUnitEvent(pawn, hero, ConvertUnitEvent(297))\n"
    "  call TriggerAddAction(pawn, function OnPawn)\n"
    "  call TriggerRegisterPlayerUnitEvent(drop, Player(0), ConvertPlayerUnitEvent(48), null)\n"
    "  call TriggerRegisterUnitEvent(drop, hero, ConvertUnitEvent(85))\n"
    "  call TriggerAddAction(drop, function OnDrop)\n"
    "  call TriggerRegisterPlayerUnitEvent(orders, Player(0), EVENT_PLAYER_UNIT_ISSUED_ORDER, null)\n"
    "  call TriggerRegisterPlayerUnitEvent(orders, Player(0), EVENT_PLAYER_UNIT_ISSUED_POINT_ORDER, null)\n"
    "  call TriggerRegisterPlayerUnitEvent(orders, Player(0), EVENT_PLAYER_UNIT_ISSUED_TARGET_ORDER, null)\n"
    "  call TriggerAddAction(orders, function OnIssued)\n"
    "endfunction\n";

static bool pie_run(char const *function) {
    jass_callbyname(level.vm, function, false);
    return !jass_rterror_pending(level.vm);
}

static bool pie_load(void) {
    bool const loaded = run_test_jass(pie_jass);
    T_ASSERT(loaded);
    return loaded;
}

static void pie_frames(uint32_t count) {
    FOR_LOOP(i, count) {
        level.time += FRAMETIME;
        G_RunEntities();
        G_RunEvents();
        jass_runevents(level.vm);
    }
}

TEST(wc3_pawn_item_events, immediate_sale_preserves_context_in_nested_callbacks) {
    pieFixture_t f;
    pie_setup(&f, 210, true);
    if (!pie_load()) return;
    T_ASSERT(pie_run("Immediate"));
    pie_frames(3);
    T_EQ(game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD], 1049);
}

TEST(wc3_pawn_item_events, client_pawn_walk_emits_item_events_but_no_issued_order) {
    pieFixture_t f;
    pie_setup(&f, 306, false);
    if (!pie_load()) return;
    T_ASSERT(G_OrderPawnItem(f.hero, f.first, f.shop));
    T_EQ(G_ScriptCurrentOrderId(f.hero), G_OrderId("dropitem"));
    pie_frames(30);
    T_ASSERT(pie_run("CheckWalkSale"));
}

TEST(wc3_pawn_item_events, stop_cancels_the_script_pawn_walk) {
    pieFixture_t f;
    pie_setup(&f, 400, false);
    if (!pie_load()) return;
    T_ASSERT(pie_run("Start"));
    pie_frames(1);
    T_ASSERT(pie_run("Cancel"));
    pie_frames(30);
    T_ASSERT(pie_run("CheckCanceled"));
}

TEST(wc3_pawn_item_events, a_callback_that_removes_the_item_cannot_pay_for_it) {
    pieFixture_t f;
    pie_setup(&f, 210, false);
    if (!pie_load()) return;
    T_ASSERT(pie_run("RemoveDuringDrop"));
    T_EQ(game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD], 1000);
    T_NULL(G_InventoryItem(f.hero, 0));
}

TEST(wc3_pawn_item_events, nested_removal_does_not_invalidate_the_outer_sale) {
    pieFixture_t f;
    pie_setup(&f, 210, true);
    if (!pie_load()) return;
    T_ASSERT(pie_run("NestedRemoval"));
    T_EQ(game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_GOLD], 1016);
    T_NULL(G_InventoryItem(f.hero, 0));
    T_NULL(G_InventoryItem(f.hero, 1));
}
#endif
