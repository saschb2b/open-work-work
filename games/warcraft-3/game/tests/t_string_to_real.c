#ifdef BZ_TESTS
/* S2R reads what 1.29.2 read on tools/parity/probes/string-to-real.j (2026-12-13): an optional sign, digits and one
 * '.', up to the first other character; no spaces before, no exponent, no ','. It keeps nine significant digits and
 * scales them by its own table of tenths, truncating to float, so S2R("1.5") is 1.50000012 there. Each value below is
 * the float's mantissa as 1.29.2 gave it, read by doubling or halving it into [2^23, 2^24) and R2I. S2R used atoi
 * and read only the integer part: S2R("1.5") was 1.0 (#973). */
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

#define S2R_TEST_HELPER \
    "function Bits takes string s, integer scale returns integer\n" \
    "  local real v = S2R(s)\n" \
    "  loop\n" \
    "    exitwhen scale == 0\n" \
    "    if scale > 0 then\n" \
    "      set v = v * 2.0\n" \
    "      set scale = scale - 1\n" \
    "    else\n" \
    "      set v = v / 2.0\n" \
    "      set scale = scale + 1\n" \
    "    endif\n" \
    "  endloop\n" \
    "  return R2I(v)\n" \
    "endfunction\n" \
    "function Check takes string s, integer scale, integer want returns nothing\n" \
    "  call BJassAssert(Bits(s, scale) == want, \"S2R(\" + s + \") gave \" + I2S(Bits(s, scale)) + \", 1.29.2 \" + I2S(want))\n" \
    "endfunction\n"

TEST(wc3_string_to_real, reads_a_sign_digits_and_one_point_up_to_the_first_other_character) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(S2R_TEST_HELPER
        "function main takes nothing returns nothing\n"
        "  call Check(\"1.5\", 23, 12582913)\n"
        "  call Check(\"+1.5\", 23, 12582913)\n"
        "  call Check(\"-1.5\", 23, -12582913)\n"
        "  call Check(\"2.5abc\", 22, 10485760)\n"
        "  call Check(\"1.5.5\", 23, 12582913)\n"
        "  call Check(\".5\", 24, 8388608)\n"
        "  call Check(\"-.5\", 24, -8388608)\n"
        "  call Check(\"5.\", 0, 5)\n"
        "  call Check(\"12abc\", 0, 12)\n"
        "  call Check(\"1e3\", 0, 1)\n"
        "  call Check(\"1,5\", 0, 1)\n"
        "  call Check(\"  1.5\", 23, 0)\n"
        "  call Check(\"\", 0, 0)\n"
        "  call Check(\"-\", 0, 0)\n"
        "  call Check(\"--1\", 0, 0)\n"
        "  call Check(\"inf\", 0, 0)\n"
        "  call Check(\"0x10\", 0, 0)\n"
        "  call BJassAssert(R2SW(S2R(\"-0\"), 1, 6) == \"0.000000\", \"-0 reads as 0\")\n"
        "endfunction\n"));
}

TEST(wc3_string_to_real, rounds_as_1_29_2_does) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(S2R_TEST_HELPER
        "function main takes nothing returns nothing\n"
        /* "0.1" and "0.10" differ: each count of decimals has its own tenth */
        "  call Check(\"0.1\", 27, 13421774)\n"
        "  call Check(\"0.10\", 27, 13421773)\n"
        "  call Check(\"0.7\", 24, 11744052)\n"
        "  call Check(\"100.1\", 17, 13120308)\n"
        "  call Check(\"3.14159\", 22, 13176785)\n"
        "  call Check(\"12345.6789\", 10, 12641975)\n"
        /* whole numbers truncate: 16777219 and 2147483647 have no float, and neither has 2^31 once its ninth digit
         * is read */
        "  call Check(\"16777219\", 0, 16777218)\n"
        "  call Check(\"2147483647\", -1, 1073741760)\n"
        "  call Check(\"2147483648\", -1, 1073741760)\n"
        "  call Check(\"4294967295\", -2, 1073741760)\n"
        /* nine significant digits: the rest of the fraction is dropped, a further whole digit multiplies by 10 */
        "  call Check(\"0.123456789\", 27, 16570090)\n"
        "  call Check(\"0.8883316781\", 24, 14903733)\n"
        "  call Check(\"123456789.5\", -3, 15432098)\n"
        "  call Check(\"9719793739.69778088\", -10, 9491985)\n"
        "  call Check(\"857006.7316436563\", 4, 13712108)\n"
        /* the smallest tenth is 1e-37; past it, and past float's range, S2R gives 0 */
        "  call Check(\"0.0000000000000000000000000000000000001\", 146, 8920300)\n"
        "  call Check(\"0.00000000000000000000000000000000000001\", 150, 0)\n"
        "  call BJassAssert(S2R(\"340282360000000000000000000000000000000\") > 0.0, \"3.4028236e38 reads\")\n"
        "  call BJassAssert(S2R(\"341000000000000000000000000000000000000\") == 0.0, \"3.41e38 is past float\")\n"
        "  call BJassAssert(S2R(\"9999999999999999999999999999999999999999\") == 0.0, \"1e40 is past float\")\n"
        "endfunction\n"));
}
#endif
