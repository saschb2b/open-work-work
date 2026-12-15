#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_jass_auto_precision, trim_after_rounding_before_padding) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(R2SW(1.5, 0, -1) == \"1.5\", \"fraction\")\n"
        "  call BJassAssert(R2SW(1.23456789, 0, -9) == \"1.234568\", \"round\")\n"
        "  call BJassAssert(R2SW(-0.25, 8, -2) == \"-     0.25\", \"sign and width\")\n"
        "  call BJassAssert(R2SW(2.0, 8, -2) == \"      2.0\", \"whole width\")\n"
        "  call BJassAssert(R2SW(0.0000001, 0, -1) == \"0.0\", \"below precision\")\n"
        "endfunction\n"));
}
#endif
