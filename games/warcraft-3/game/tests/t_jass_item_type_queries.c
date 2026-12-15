#ifdef BZ_TESTS
#include "t_utils.h"

/* ItemData traits from the 1.29.2 Manual of Health and its non-powerup controls. */
static char const jass_item_type_rows[] =
    "ID;PWXL;N;EBB;Y4;X5\n"
    "C;Y1;X1;K\"itemID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"powerup\"\n"
    "C;Y1;X4;K\"pawnable\"\nC;Y1;X5;K\"sellable\"\n"
    "C;Y2;X1;K\"manh\"\nC;Y2;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y2;X3;K1\nC;Y2;X4;K1\nC;Y2;X5;K0\n"
    "C;Y3;X1;K\"ratc\"\nC;Y3;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y3;X3;K0\nC;Y3;X4;K1\nC;Y3;X5;K1\n"
    "C;Y4;X1;K\"ches\"\nC;Y4;X2;K\"TestUI\\Models\\anim_pulse.mdx\"\n"
    "C;Y4;X3;K0\nC;Y4;X4;K0\nC;Y4;X5;K0\nE\n";

static void jass_item_type_check(cstring_t script) {
    setup_test_world();
    slkTestData_t *rows = parse_slk_string(jass_item_type_rows);
    slkTestData_t *previous = G_SetSLKRows("ItemData", rows);
    T_ASSERT(run_test_jass_reforged(script));
    G_SetSLKRows("ItemData", previous);
    free_slk_rows(rows);
}

TEST(wc3_jass_item_type_queries, powerup_checks_the_rawcode_without_an_item_handle) {
    jass_item_type_check(
        "function main takes nothing returns nothing\n"
        "    call BJassAssert(IsItemIdPowerup('manh'), \"Manual of Health is a powerup\")\n"
        "    call BJassAssert(not IsItemIdPowerup('ratc'), \"Claws are not a powerup\")\n"
        "    call BJassAssert(not IsItemIdPowerup('XXXX'), \"unknown type is not a powerup\")\n"
        "endfunction\n");
}

TEST(wc3_jass_item_type_queries, pawnable_uses_the_type_flag_and_ignores_item_overrides) {
    jass_item_type_check(
        "function main takes nothing returns nothing\n"
        "    local item manual = CreateItem('manh', 0.0, 0.0)\n"
        "    local item chest = CreateItem('ches', 32.0, 0.0)\n"
        "    call BJassAssert(IsItemIdPawnable('manh'), \"Manual of Health is pawnable\")\n"
        "    call BJassAssert(not IsItemIdSellable('manh'), \"merchant stock uses its own flag\")\n"
        "    call BJassAssert(IsItemIdPawnable('ratc'), \"Claws are pawnable\")\n"
        "    call BJassAssert(not IsItemIdPawnable('ches'), \"chest is authored unpawnable\")\n"
        "    call BJassAssert(not IsItemIdPawnable('XXXX'), \"unknown type is not pawnable\")\n"
        "    call BJassAssert(manual != null and chest != null, \"both item instances exist\")\n"
        "    call SetItemPawnable(manual, false)\n"
        "    call SetItemPawnable(chest, true)\n"
        "    call BJassAssert(not IsItemPawnable(manual) and IsItemIdPawnable(GetItemTypeId(manual)), \"negative override affects only instance\")\n"
        "    call BJassAssert(IsItemPawnable(chest) and not IsItemIdPawnable(GetItemTypeId(chest)), \"positive override affects only instance\")\n"
        "    call RemoveItem(manual)\n"
        "    call RemoveItem(chest)\n"
        "endfunction\n");
}
#endif
