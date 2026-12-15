#ifdef BZ_TESTS
#include "t_utils.h"
#include "t_drop_inventory.h"

/* The second instant order replaces the first before either item reaches the ground (#2020). */
TEST(wc3_instant_point, drop_uses_the_supplied_widget_on_the_next_tick) {
    setup_test_world();
    slkTestData_t *items = parse_slk_string(jass_drop_slot_items);
    slkTestData_t *abilities = parse_slk_string(jass_drop_slot_abilities);
    slkTestData_t *olditems = G_SetSLKRows("ItemData", items);
    slkTestData_t *oldabil = G_SetSLKRows("AbilityData", abilities);
    bool const loaded = run_test_jass_reforged(
        "globals\n"
        "  unit u = null\n"
        "  item a = null\n"
        "  item b = null\n"
        "  integer events = 0\n"
        "endglobals\n"
        "function Count takes nothing returns nothing\n"
        "  call BJassAssert(GetUnitCurrentOrder(u) == 852001, \"drop still current\")\n"
        "  call BJassAssert(GetManipulatedItem() == b, \"drop widget\")\n"
        "  if events == 0 then\n"
        "    call BJassAssert(GetTriggerEventId() == EVENT_PLAYER_UNIT_DROP_ITEM, \"player first\")\n"
        "  else\n"
        "    call BJassAssert(GetTriggerEventId() == EVENT_UNIT_DROP_ITEM, \"unit second\")\n"
        "  endif\n"
        "  set events = events + 1\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  set u = CreateUnit(Player(0), 'Hpal', 0.0, 0.0, 0.0)\n"
        "  set a = UnitAddItemById(u, 'ratc')\n"
        "  set b = UnitAddItemById(u, 'pman')\n"
        "  call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_ISSUED_POINT_ORDER)\n"
        "  call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_ISSUED_TARGET_ORDER)\n"
        "  call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_ISSUED_ORDER)\n"
        "  call TriggerRegisterUnitEvent(t, u, EVENT_UNIT_DROP_ITEM)\n"
        "  call TriggerRegisterPlayerUnitEvent(t, Player(0), EVENT_PLAYER_UNIT_DROP_ITEM, null)\n"
        "  call TriggerAddAction(t, function Count)\n"
        "  call BJassAssert(not IssuePointOrderById(u, 852001, 32, 0), \"missing widget\")\n"
        "  call BJassAssert(not IssueInstantPointOrder(u, \"move\", 32, 0, a), \"instant move\")\n"
        "  call BJassAssert(not IssueInstantPointOrderById(u, 852001, 32, 0, null), \"null widget\")\n"
        "  call BJassAssert(not IssueInstantPointOrderById(u, 852001, 32, 0, u), \"unit widget\")\n"
        "  call SetItemDroppable(a, false)\n"
        "  call BJassAssert(not IssueInstantPointOrderById(u, 852001, 32, 0, a), \"locked item\")\n"
        "  call SetItemDroppable(a, true)\n"
        "  call BJassAssert(GetUnitCurrentOrder(u) == 0, \"rejected orders leave hero idle\")\n"
        "  call BJassAssert(IssueInstantPointOrder(u, \"dropitem\", 32, 0, a), \"named drop\")\n"
        "  call BJassAssert(GetUnitCurrentOrder(u) == 852001, \"current drop\")\n"
        "  call BJassAssert(IssueInstantPointOrderById(u, 852001, 48, 0, b), \"replace by id\")\n"
        "  call BJassAssert(UnitHasItem(u, a) and UnitHasItem(u, b) and events == 0, \"pending\")\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(UnitHasItem(u, a) and not UnitHasItem(u, b), \"only second dropped\")\n"
        "  call BJassAssert(GetUnitCurrentOrder(u) == 0 and events == 2, \"idle after one drop\")\n"
        "endfunction\n");
    T_ASSERT(loaded);
    if (loaded) {
        G_RunEntities();
        G_RunEventsNow();
        jass_callbyname(level.vm, "Verify", false);
        if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s\n", jass_rterror_message(level.vm));
        T_ASSERT(!jass_rterror_pending(level.vm));
    }
    G_SetSLKRows("ItemData", olditems);
    G_SetSLKRows("AbilityData", oldabil);
    free_slk_rows(items);
    free_slk_rows(abilities);
}
#endif
