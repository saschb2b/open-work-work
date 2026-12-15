#ifdef BZ_TESTS
#include "t_utils.h"

/* Run each assertion in its own script so a failed comparison cannot hide later rows. */
static void jass_real_compare_check(cstring_t expression) {
    char script[470];
    snprintf(script, sizeof(script),
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(%s, \"%s\")\n"
        "endfunction\n", expression, expression);
    T_ASSERT(run_test_jass(script));
}

TEST(wc3_jass_real_compare, equality_uses_the_measured_real_tolerance) {
    static cstring_t const expressions[] = {
        "0.0 == 0.000001",
        "0.0 == 0.00099",
        "not (0.0 == 0.001)",
        "not (0.0 == -0.001)",
        "1.0 == 1.0005",
        /* These exact floats straddle 0.001 from 1.0. Retail rounds 1.001 to the lower one. */
        "1.0 == (I2R(8396996) / 8388608.0)",
        "not (1.0 == (I2R(8396997) / 8388608.0))",
        "(I2R(8396996) / 8388608.0) == 1.0",
        "not (1.0 == (1.0 + 0.00101))",
        "100.0 == (100.0 + 0.001)",
        "10000.0 == (10000.0 + 0.0011)",
        "1000000.0 == (I2R(16000000) / 16.0)",
        "not (1000000.0 == (I2R(16000001) / 16.0))",
        "not ((-I2R(16000001) / 16.0) == -1000000.0)",
        "-5.0 == (-5.0 + 0.001)",
        "(0.1 + 0.2) == 0.3",
        "1 == 1.0",
        "1 == 1.0001",
        "not (1000000 == (I2R(16000001) / 16.0))",
        "not (16777216 == 16777217)",
    };
    for (size_t i = 0; i < sizeof(expressions) / sizeof(expressions[0]); ++i)
        jass_real_compare_check(expressions[i]);
}

TEST(wc3_jass_real_compare, inequality_has_its_own_real_boundary) {
    static cstring_t const expressions[] = {
        "1.0 != 1.0001",
        "1.0 != 1.00001",
        "1.0 != (I2R(8388609) / 8388608.0)",
        "(I2R(8388609) / 8388608.0) != 1.0",
        "1000000.0 != (I2R(16000001) / 16.0)",
        "not (1000000.0 != (I2R(16000000) / 16.0))",
        "not (1 != 1.0)",
        "1 != 1.0001",
        "1000000 != (I2R(16000001) / 16.0)",
        "16777216 != 16777217",
        "1.0 < 1.0001 and not (1.0001 <= 1.0) and not (1.0 >= 1.0001)",
    };
    for (size_t i = 0; i < sizeof(expressions) / sizeof(expressions[0]); ++i)
        jass_real_compare_check(expressions[i]);
}
#endif
