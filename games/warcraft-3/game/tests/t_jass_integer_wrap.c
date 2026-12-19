#ifdef BZ_TESTS
#include "t_utils.h"

/* 1.29.2's integers wrap at 32 bits and the sign of the lowest one does not turn (measured with
 * tools/parity/probes/jass-precedence.j and jass-pure.j). The operators must not reach C's undefined signed overflow:
 * run this test with --asan to see one that does. */
TEST(wc3_jass_integer_wrap, sums_products_and_signs_wrap_at_32_bits) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local integer high = 2147483647\n"
        "  local integer low = 0x80000000\n"
        "  call BJassAssert(high + 1 == low, \"the highest plus one\")\n"
        "  call BJassAssert(low - 1 == high, \"the lowest minus one\")\n"
        "  call BJassAssert(high * high == 1, \"the highest squared\")\n"
        "  call BJassAssert(low * (-1) == low, \"the lowest times minus one\")\n"
        "  call BJassAssert(-low == low, \"the sign of the lowest\")\n"
        "  call BJassAssert(-low / 2 == -1073741824, \"half of it\")\n"
        "endfunction\n"));
}
#endif
