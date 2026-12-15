#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_jass_long_fraction, numerator_and_decimal_scale_wrap_independently) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local real scale = 8388608.0\n"
        "  call BJassAssert(R2I(1.1234567890 * scale) == 15733165, \"ten digits\")\n"
        "  call BJassAssert(R2I(0.3000000000 * scale) == -7703879, \"negative numerator\")\n"
        "  call BJassAssert(R2I(0.123456789012 * scale) == 12654330, \"both wrap negative\")\n"
        "  call BJassAssert(R2I(0.12345678901234567890123456789 * scale) == -9631574, \"negative scale\")\n"
        "  call BJassAssert(R2I(0.1234567890123456789012345678901 * scale) == -947820, \"last nonzero scale\")\n"
        "endfunction\n"));
}
#endif
