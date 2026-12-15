#ifdef BZ_TESTS
#include "t_utils.h"

/* Exact reference operands use integer mantissas and binary scales. A failed row cannot abort the other rows. */
static void jass_real_precision_check(cstring_t expression) {
    char script[690];
    snprintf(script, sizeof(script),
        "function ExactReal takes integer number, integer scale returns real\n"
        "  return I2R(number) / I2R(scale)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(%s, \"%s\")\n"
        "endfunction\n", expression, expression);
    T_ASSERT(run_test_jass(script));
}

TEST(wc3_jass_real_precision, decimal_literals_use_the_written_fraction_and_wrapped_whole) {
    static cstring_t const expressions[] = {
        "not (1.1 != ExactReal(9227468, 8388608))",
        "not (-1.1 != ExactReal(-9227468, 8388608))",
        "1.1 != ExactReal(9227469, 8388608)",
        "not (0.29 != ExactReal(9730785, 33554432))",
        "not (4.35 != ExactReal(9122611, 2097152))",
        "not (0.7 != ExactReal(11744052, 16777216))",
        "not (.5 != ExactReal(1, 2)) and not (1. != I2R(1))",
        "not (0.1 != ExactReal(13421774, 134217728))",
        "not (0.10 != ExactReal(13421773, 134217728))",
        "not (1.9999999 != I2R(2)) and not (-1.9999999 != I2R(-2))",
        "not (1.99999990 != ExactReal(16777215, 8388608))",
        "not (1.123456789 != ExactReal(9424238, 8388608))",
        "not (0.0078125 != ExactReal(8388609, 1073741824))",
        "R2I(2147483647.0) == 2147483520",
        "R2I(3000000000.0) == -1294967296 and R2I(-3000000000.0) == 1294967296",
        "not (4294967295.5 != ExactReal(-1, 2)) and not (4294967296.5 != ExactReal(1, 2))",
    };
    for (size_t i = 0; i < sizeof(expressions) / sizeof(expressions[0]); ++i)
        jass_real_precision_check(expressions[i]);
}

TEST(wc3_jass_real_precision, real_sums_align_one_guard_bit_and_discard_a_23_bit_gap) {
    static cstring_t const expressions[] = {
        "not (I2R(1000000) + ExactReal(1, 16) != I2R(1000000))",
        "not (ExactReal(1, 16) + I2R(1000000) != I2R(1000000))",
        "ExactReal(16000001, 16) != I2R(1000000)",
        "not (I2R(1000000) + ExactReal(1, 8) != ExactReal(16000002, 16))",
        "not (ExactReal(16000001, 16) + ExactReal(1, 16) != ExactReal(16000001, 16))",
        "not (I2R(2) - ExactReal(1, 8388608) != I2R(2))",
        "not (I2R(1) - ExactReal(1, 8388608) != I2R(1))",
        "not (I2R(1) - ExactReal(12582913, 8388608) / I2R(4194304) != ExactReal(16777209, 16777216))",
        "not (ExactReal(12582913, 8388608) / I2R(4194304) - I2R(1) != ExactReal(-16777210, 16777216))",
        "not (-I2R(1) + ExactReal(12582913, 8388608) / I2R(4194304) != ExactReal(-16777210, 16777216))",
        "not (ExactReal(10485761, 8388608) - ExactReal(8388609, 8388608) != ExactReal(1, 4))",
        "not (ExactReal(10485761, 8388608) + ExactReal(12582913, 16777216) != I2R(2))",
    };
    for (size_t i = 0; i < sizeof(expressions) / sizeof(expressions[0]); ++i)
        jass_real_precision_check(expressions[i]);
}

TEST(wc3_jass_real_precision, arithmetic_feeds_comparison_and_integer_conversion) {
    static cstring_t const expressions[] = {
        "1.0 == 1.001 and 1.0 != 1.001",
        "1.0 == (1.0 + 0.001) and 1.0 != (1.0 + 0.001)",
        "10000.0 == (10000.0 + 0.0011) and not (10000.0 != (10000.0 + 0.0011))",
        "1000000.0 == (1000000.0 + 0.1) and not (1000000.0 != (1000000.0 + 0.1))",
        "1000000.0 == 1000000.1 and not (1000000.0 != 1000000.1)",
        "R2I(1.1 * 10.0) == 10 and R2I(-1.1 * 10.0) == -10",
        "R2I(ExactReal(9227468, 8388608) * I2R(10)) == 10",
        "R2I(ExactReal(9227469, 8388608) * I2R(10)) == 11",
        "R2I(0.7 * 10.0) == 7",
        "R2I(I2R(2999) / 100.0 * 100.0) == 2999 and R2I(I2R(3) / 10.0 * 10.0) == 3",
        "R2I(ExactReal(16777215, 8388608)) == 1 and R2I(ExactReal(-16777215, 8388608)) == -1",
        "R2I(I2R(1500000000) * I2R(2)) == 2147483647",
        "not (0.0 == 0.001) and 0.0 != 0.001",
        "not (16777216 == 16777217) and 16777217 - 16777216 == 1",
    };
    for (size_t i = 0; i < sizeof(expressions) / sizeof(expressions[0]); ++i)
        jass_real_precision_check(expressions[i]);
}
#endif
