#ifdef BZ_TESTS
/* The 1.29.2 probe in #1057 builds the large real at runtime to avoid literal parsing. */
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

TEST(wc3_integer_clamps, decimal_prefix_and_overflow) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local integer lo = -2147483647 - 1\n"
        "  call BJassAssert(S2I(\"3000000000\") == 2147483647, \"positive overflow\")\n"
        "  call BJassAssert(S2I(\"-3000000000\") == lo, \"negative overflow\")\n"
        "  call BJassAssert(S2I(\"9999999999999999999999999999999999999999\") == 2147483647, \"long overflow\")\n"
        "  call BJassAssert(S2I(\"2147483646\") == 2147483646, \"integer precision\")\n"
        "  call BJassAssert(S2I(\"  +1.5\") == 1, \"spaces and sign\")\n"
        "  call BJassAssert(S2I(\"1e3\") == 1, \"exponent\")\n"
        "  call BJassAssert(S2I(\".5\") == 0, \"no leading digit\")\n"
        "  call BJassAssert(S2I(\"0x10\") == 0, \"decimal only\")\n"
        "endfunction\n"));
}

TEST(wc3_integer_clamps, real_truncation_and_overflow) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local real big = S2R(\"3000000000\") * 1000.0\n"
        "  local integer lo = -2147483647 - 1\n"
        "  call BJassAssert(R2I(big) == 2147483647, \"positive real overflow\")\n"
        "  call BJassAssert(R2I(-big) == lo, \"negative real overflow\")\n"
        "  call BJassAssert(R2I(1073741824.0 * 2.0) == 2147483647, \"first real past max\")\n"
        "  call BJassAssert(R2I(2147483520.0) == 2147483520, \"last real below max\")\n"
        "  call BJassAssert(R2I(-1.75) == -1, \"truncate toward zero\")\n"
        "endfunction\n"));
}
#endif
