#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_jass_real_product, truncate_signed_products_without_losing_quotient_precision) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local real pct = I2R(100)\n"
        "  local real q = I2R(2999) / pct\n"
        "  call BJassAssert(R2I(0.29 * pct) == 28 and R2I(-0.29 * pct) == -28, \"signed percent\")\n"
        "  call BJassAssert(R2I(pct * 4.35) == 434 and R2I(pct * -4.35) == -434, \"signed cost\")\n"
        "  call BJassAssert(R2I(q * 524288.0) == 15723398 and R2I(q * pct) == 2999, \"round trip\")\n"
        "  call BJassAssert(R2I(1.0 / -10.0 * 134217728.0) == -13421774, \"negative divisor\")\n"
        "  call BJassAssert(R2I(-7.0 / pct * 1073741824.0) == -75161928, \"negative dividend\")\n"
        "  call BJassAssert(not (7.0 / 3.0 != 7.0 * (1.0 / 3.0)), \"reciprocal first\")\n"
        "  call BJassAssert(R2I(49.0 / 7.0 * 67108864.0) == 469762048, \"exact quotient\")\n"
        "endfunction\n"));
}
#endif
