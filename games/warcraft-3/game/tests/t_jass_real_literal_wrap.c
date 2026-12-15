#ifdef BZ_TESTS
#include "t_utils.h"

/* A decimal literal wraps its whole part before it becomes a real. This is separate from R2I's clamp. */
TEST(wc3_jass_real_literal_wrap, decimal_whole_parts_wrap_before_conversion) {
    static cstring_t const expressions[] = {
        "R2I(2147483648.0) == (-2147483647 - 1)",
        "R2I(3000000000.0) == -1294967296",
        "R2I(-3000000000.0) == 1294967296",
        "4294967295.5 == -0.5",
        "4294967296.5 == 0.5",
    };
    for (size_t i = 0; i < sizeof(expressions) / sizeof(expressions[0]); ++i) {
        char script[350];
        snprintf(script, sizeof(script),
            "function main takes nothing returns nothing\n"
            "  call BJassAssert(%s, \"%s\")\n"
            "endfunction\n", expressions[i], expressions[i]);
        T_ASSERT(run_test_jass(script));
    }
}

TEST(wc3_jass_real_literal_wrap, runtime_values_and_string_inputs_keep_their_clamp) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local real runtime = I2R(1500000000) * 2.0\n"
        "  local real fromString = S2R(\"3000000000\") * 1000.0\n"
        "  local real belowTwo = I2R(16777215) / 8388608.0\n"
        "  local integer low = -2147483647 - 1\n"
        "  call BJassAssert(R2I(runtime) == 2147483647 and R2I(-runtime) == low, \"runtime clamp\")\n"
        "  call BJassAssert(R2I(fromString) == 2147483647 and R2I(-fromString) == low, \"S2R followed by clamp\")\n"
        "  call BJassAssert(S2I(\"3000000000\") == 2147483647 and S2I(\"-3000000000\") == low, \"S2I clamp\")\n"
        "  call BJassAssert(R2I(belowTwo) == 1 and R2I(-belowTwo) == -1, \"R2I truncates a known float\")\n"
        "  call BJassAssert(1.5 == 1.5 and 1.5 > 1.0, \"ordinary decimal value\")\n"
        "endfunction\n"));
}
#endif
