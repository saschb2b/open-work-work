#ifdef BZ_TESTS
#include "t_utils.h"

/* potion-callback.j (#2535), plus a recursive use and a replacement in the same slot. */
static void clarity_order(int mode) {
    setup_test_world();
    slkTestData_t *items = parse_slk_string(
        "ID;PWXL;N;EBB;Y2;X6\n"
        "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"abilList\"\nC;Y1;X4;K\"uses\"\n"
        "C;Y1;X5;K\"usable\"\nC;Y1;X6;K\"perishable\"\n"
        "C;Y2;X1;K\"pclr\"\nC;Y2;X2;K\"item.mdl\"\nC;Y2;X3;K\"AIpr\"\nC;Y2;X4;K1\nC;Y2;X5;K1\nC;Y2;X6;K1\nE\n");
    slkTestData_t *abil = parse_slk_string(
        "ID;PWXL;N;EBB;Y3;X10\n"
        "C;Y1;X1;K\"alias\"\nC;Y1;X2;K\"code\"\nC;Y1;X3;K\"DataA1\"\n"
        "C;Y1;X4;K\"DataC1\"\nC;Y1;X5;K\"DataD1\"\nC;Y1;X6;K\"DataE1\"\n"
        "C;Y1;X7;K\"DataB1\"\nC;Y1;X8;K\"Dur1\"\nC;Y1;X9;K\"HeroDur1\"\nC;Y1;X10;K\"levels\"\n"
        "C;Y2;X1;K\"AInv\"\nC;Y2;X2;K\"AInv\"\nC;Y2;X3;K6\nC;Y2;X4;K1\nC;Y2;X5;K1\nC;Y2;X6;K1\nC;Y2;X10;K1\n"
        "C;Y3;X1;K\"AIpr\"\nC;Y3;X2;K\"AIpr\"\nC;Y3;X7;K200\nC;Y3;X8;K45\nC;Y3;X9;K45\nC;Y3;X10;K1\nE\n");
    slkTestData_t *oi = G_SetSLKRows("ItemData", items), *oa = G_SetSLKRows("AbilityData", abil);
    char script[4096];
    snprintf(script, sizeof(script),
        "globals\n unit u\n item i\n item other\n integer n = 0\n integer mode = %d\nendglobals\n"
        "function Listen takes nothing returns nothing\n"
        "  if GetIssuedOrderId() == 852009 then\n"
        "    call BJassAssert(GetUnitCurrentOrder(u) == 852009 and UnitHasItem(u,other), \"nested drink\")\n"
        "    return\n"
        "  endif\n"
        "  call BJassAssert(GetIssuedOrderId() == 852008, \"slot one\")\n"
        "  set n = n + 1\n"
        "  if GetTriggerEventId() == EVENT_PLAYER_UNIT_ISSUED_ORDER then\n"
        "    call BJassAssert(n == 1 and GetUnitCurrentOrder(u) == 852008, \"player first\")\n"
        "    call BJassAssert(UnitItemInSlot(u,0) == i and GetItemCharges(i) == 1, \"still carried\")\n"
        "    if mode == 1 then\n"
        "      call IssuePointOrder(u, \"move\", 800, 800)\n"
        "    elseif mode == 2 then\n"
        "      call RemoveItem(i)\n"
        "      set other = UnitAddItemById(u,'pclr')\n"
        "    elseif mode == 3 then\n"
        "      call RemoveUnit(u)\n"
        "    elseif mode == 4 then\n"
        "      call BJassAssert(not UnitUseItem(u,i), \"recursive use refused\")\n"
        "    elseif mode == 5 then\n"
        "      set other = UnitAddItemById(u,'pclr')\n"
        "      call BJassAssert(UnitUseItem(u,other), \"different item accepted\")\n"
        "      call BJassAssert(GetIssuedOrderId() == 852008, \"outer context restored\")\n"
        "    endif\n"
        "  elseif mode == 1 then\n"
        "    call BJassAssert(GetUnitCurrentOrder(u) == 851986, \"unit sees move\")\n"
        "  elseif mode == 3 or mode == 5 then\n"
        "    call BJassAssert(GetUnitCurrentOrder(u) == 0, \"drink interrupted\")\n"
        "  else\n"
        "    call BJassAssert(GetUnitCurrentOrder(u) == 852008, \"unit sees drink\")\n"
        "  endif\n"
        "  call BJassAssert(GetUnitState(u,UNIT_STATE_MANA) == 0., \"no early mana\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  set u = CreateUnit(Player(0),'Hpal',0.,0.,0.)\n"
        "  set i = UnitAddItemById(u,'pclr')\n"
        "  call SetUnitState(u,UNIT_STATE_MANA,0.)\n"
        "  call TriggerRegisterPlayerUnitEvent(t,Player(0),EVENT_PLAYER_UNIT_ISSUED_ORDER,null)\n"
        "  call TriggerRegisterUnitEvent(t,u,EVENT_UNIT_ISSUED_ORDER)\n"
        "  call TriggerAddAction(t,function Listen)\n"
        "  call BJassAssert(UnitUseItem(u,i), \"accepted\")\n"
        "  call BJassAssert(n == 2, \"both callbacks before return\")\n"
        "  if mode == 1 then\n"
        "    call BJassAssert(GetUnitCurrentOrder(u) == 851986 and UnitHasItem(u,i), \"move survives\")\n"
        "  elseif mode == 2 then\n"
        "    call BJassAssert(UnitItemInSlot(u,0) == other and GetItemCharges(other) == 1, \"new item safe\")\n"
        "  elseif mode == 3 then\n"
        "    call BJassAssert(UnitItemInSlot(u,0) == i, \"inventory survives dispatch\")\n"
        "  elseif mode == 5 then\n"
        "    call BJassAssert(UnitHasItem(u,i) and not UnitHasItem(u,other), \"only nested drink spent\")\n"
        "  else\n"
        "    call BJassAssert(GetUnitCurrentOrder(u) == 0 and not UnitHasItem(u,i), \"drink finished\")\n"
        "  endif\n"
        "endfunction\n", mode);
    T_ASSERT(run_test_jass_reforged(script));
    G_SetSLKRows("ItemData", oi);
    G_SetSLKRows("AbilityData", oa);
    free_slk_rows(items);
    free_slk_rows(abil);
}

TEST(wc3_clarity_order, observe) { clarity_order(0); }
TEST(wc3_clarity_order, replace) { clarity_order(1); }
TEST(wc3_clarity_order, remove_item) { clarity_order(2); }
TEST(wc3_clarity_order, remove_unit) { clarity_order(3); }
TEST(wc3_clarity_order, reenter) { clarity_order(4); }
TEST(wc3_clarity_order, nested) { clarity_order(5); }
#endif
