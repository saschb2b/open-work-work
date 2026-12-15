#ifdef BZ_TESTS
#include "t_utils.h"

/* The Peasant has no pack. The Footman's authored Aihn still requires Backpack (#2530). */
TEST(wc3_item_parity, script_inventory_on_peasant) {
    reset_entities();
    setup_test_world();
    ((mapInfo_t *)level.mapinfo)->players[0].playerType = kPlayerTypeHuman;
    ((mapInfo_t *)level.mapinfo)->players[1].playerType = kPlayerTypeComputer;
    T_ASSERT(run_test_jass(
        "function CheckPack takes player p returns nothing\n"
        "  local unit u = CreateUnit(p, 'hpea', 0, 0, 0)\n"
        "  local item it = CreateItem('ratf', 0, 0)\n"
        "  call BJassAssert(UnitInventorySize(u) == 0, \"initial\")\n"
        "  call BJassAssert(UnitAddAbility(u, 'AInv'), \"add inventory\")\n"
        "  call BJassAssert(UnitInventorySize(u) == 6, \"six slots\")\n"
        "  call BJassAssert(UnitAddItem(u, it), \"pickup\")\n"
        "  call BJassAssert(UnitItemInSlot(u, 0) == it, \"original item\")\n"
        "  call UnitRemoveItem(u, it)\n"
        "  call BJassAssert(UnitRemoveAbility(u, 'AInv'), \"remove inventory\")\n"
        "  call BJassAssert(UnitInventorySize(u) == 0, \"removed\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local unit f = CreateUnit(Player(0), 'hfoo', 256, 0, 0)\n"
        "  call CheckPack(Player(0))\n"
        "  call CheckPack(Player(1))\n"
        "  call BJassAssert(not UnitAddAbility(f, 'AInv'), \"Backpack already present\")\n"
        "  call BJassAssert(UnitInventorySize(f) == 0, \"Backpack locked\")\n"
        "endfunction\n"));
}
#endif
