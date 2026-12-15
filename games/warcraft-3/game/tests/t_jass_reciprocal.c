#ifdef BZ_TESTS
#include "t_utils.h"

/* Use exact binary operands so literal parsing cannot hide a reciprocal error. */
TEST(wc3_jass_reciprocal, interpolates_on_both_sides_of_decimal_divisors) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local real a = I2R(10485759) / 1048576.0\n"
        "  local real b = I2R(10485761) / 1048576.0\n"
        "  local real c = I2R(13107199) / 131072.0\n"
        "  local real d = I2R(13107201) / 131072.0\n"
        "  call BJassAssert(R2I(1.0 / a * 134217728.0) == 13421775, \"below ten\")\n"
        "  call BJassAssert(R2I(1.0 / b * 134217728.0) == 13421773, \"above ten\")\n"
        "  call BJassAssert(R2I(1.0 / c * 1073741824.0) == 10737420, \"below hundred\")\n"
        "  call BJassAssert(R2I(1.0 / d * 1073741824.0) == 10737419, \"above hundred\")\n"
        "  call BJassAssert(R2I(7.0 / -d * 1073741824.0) == -75161928, \"signed product\")\n"
        "endfunction\n"));
}
#endif
