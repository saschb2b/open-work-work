#ifdef BZ_TESTS
/*
 * IsItemSellable and IsItemPawnable (common.j) read an item's ItemData "sellable" and "pawnable" columns; a
 * SetItemPawnable call overrides the second for that item. Neither was registered, so a call unwound the calling
 * thread: Thien Kiem v6.5's full-inventory trigger stopped at IsItemSellable and never sent the item home.
 */

#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);

TEST(wc3_item_sellable_pawnable, natives_read_item_data_and_the_pawnable_override) {
    T_ASSERT(run_test_jass(
        "globals\n"
        "  boolean g_done = false\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  local item yes = CreateItem('phea', 0.0, 0.0)\n"
        "  local item no = CreateItem('ktrm', 64.0, 0.0)\n"
        "  call BJassAssert(IsItemSellable(yes), \"phea is sellable\")\n"
        "  call BJassAssert(IsItemPawnable(yes), \"phea is pawnable\")\n"
        "  call BJassAssert(not IsItemSellable(no), \"ktrm is not sellable\")\n"
        "  call BJassAssert(not IsItemPawnable(no), \"ktrm is not pawnable\")\n"
        "  call SetItemPawnable(yes, false)\n"
        "  call SetItemPawnable(no, true)\n"
        "  call BJassAssert(not IsItemPawnable(yes), \"override clears pawnable\")\n"
        "  call BJassAssert(IsItemPawnable(no), \"override sets pawnable\")\n"
        "  call BJassAssert(IsItemSellable(yes), \"SetItemPawnable leaves sellable\")\n"
        "  call BJassAssert(not IsItemSellable(null), \"null item is not sellable\")\n"
        "  set g_done = true\n"
        "  call BJassAssert(g_done, \"thread ran to the end\")\n"
        "endfunction\n"));
}

#endif
