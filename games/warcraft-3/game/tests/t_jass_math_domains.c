#ifdef BZ_TESTS
#include "t_utils.h"

/* Compare through the native interface with exact zeros and the measured precision of nonzero results. */
TEST(wc3_jass_math_domains, math_natives_follow_measured_domain_and_sign_rules) {
    static struct {
        cstring_t expression;
        cstring_t expected;
        cstring_t tolerance;
    } const cases[] = {
        { "SquareRoot(-0.0001)", "0.0", "0.0" },
        { "SquareRoot(-1.0)", "0.0", "0.0" },
        { "SquareRoot(0.0)", "0.0", "0.0" },
        { "SquareRoot(2.0)", "1.4142", "0.00005" },
        { "SquareRoot(4.0)", "2.0", "0.0" },
        { "Acos(1.0001)", "0.0", "0.0" },
        { "Acos(-1.0001)", "0.0", "0.0" },
        { "Acos(2.0)", "0.0", "0.0" },
        { "Acos(1.0)", "0.0", "0.0" },
        { "Acos(-1.0)", "3.1416", "0.00005" },
        { "Acos(0.0)", "1.5708", "0.00005" },
        { "Asin(1.0001)", "0.0", "0.0" },
        { "Asin(-1.0001)", "0.0", "0.0" },
        { "Asin(2.0)", "0.0", "0.0" },
        { "Asin(1.0)", "1.5708", "0.00005" },
        { "Asin(-1.0)", "-1.5708", "0.00005" },
        { "Pow(-8.0, 0.3333)", "1.9999", "0.00005" },
        { "Pow(-2.0, 1.5)", "2.8284", "0.00005" },
        { "Pow(-2.0, 0.5)", "1.4142", "0.00005" },
        { "Pow(-2.0, -3.0)", "0.125", "0.0" },
        { "Pow(-2.0, 2.0)", "4.0", "0.0" },
        { "Pow(-2.0, 3.0)", "-8.0", "0.0" },
        { "Pow(0.0, -1.0)", "0.0", "0.0" },
        { "Pow(0.0, -2.0)", "0.0", "0.0" },
        { "Pow(0.0, 0.5)", "0.0", "0.0" },
        { "Pow(2.0, -1.0)", "0.5", "0.0" },
        { "Pow(1.0, 1000000.0)", "1.0", "0.0" },
        { "Pow(10.0, 40.0)", "0.0", "0.0" },
        { "Atan2(-0.0, -1.0)", "3.1416", "0.00005" },
        { "Atan2(1.0, 0.0)", "1.5708", "0.00005" },
        { "Atan2(-1.0, 0.0)", "-1.5708", "0.00005" },
        { "Atan2(-1.0, -1.0)", "-2.3562", "0.00005" },
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        char script[900];
        snprintf(script, sizeof(script),
            "native SquareRoot takes real x returns real\n"
            "native Acos takes real x returns real\n"
            "native Asin takes real x returns real\n"
            "native Pow takes real x, real y returns real\n"
            "native Atan2 takes real y, real x returns real\n"
            "function main takes nothing returns nothing\n"
            "  local real result = %s\n"
            "  local real expected = %s\n"
            "  local real tolerance = %s\n"
            "  call BJassAssert(result >= expected - tolerance and result <= expected + tolerance, \"%s\")\n"
            "endfunction\n", cases[i].expression, cases[i].expected, cases[i].tolerance, cases[i].expression);
        T_ASSERT(run_test_jass(script));
    }
}
#endif
