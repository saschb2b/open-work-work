#ifdef BZ_TESTS
#include "t_utils.h"

/* Tag zero compares equal to null but occupies a real slot, unlike the next allocation. */
TEST(wc3_jass_zero_tag, compare_without_losing_the_slot) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local texttag tag\n"
        "  local integer i = 0\n"
        "  loop\n"
        "    exitwhen i == 99\n"
        "    set tag = CreateTextTag()\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "  call BJassAssert(tag != null, \"tag one\")\n"
        "  set tag = CreateTextTag()\n"
        "  call BJassAssert(tag == null and not (null != tag), \"tag zero\")\n"
        "  call DestroyTextTag(tag)\n"
        "endfunction\n"));
    T_ASSERT(!level.texttags[MAX_TEXTTAGS - 1].inuse);
}
#endif
