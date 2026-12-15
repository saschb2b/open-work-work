#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_jass_real_scale, parses_long_whole_numbers_with_one_scale_product) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local real v = S2R(\"99999999999999999999\")\n"
        "  local integer i = 43\n"
        "  loop\n"
        "    exitwhen i == 0\n"
        "    set v = v / 2.0\n"
        "    set i = i - 1\n"
        "  endloop\n"
        "  call BJassAssert(R2I(v) == 11368682, \"twenty digits\")\n"
        "endfunction\n"));
}

TEST(wc3_jass_real_scale, prints_large_whole_numbers_in_decimal_steps) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local real big = I2R(1073741824) * 2.0\n"
        "  call BJassAssert(R2S(big) == \"2147483840.000\", \"first oversized integer\")\n"
        "  call BJassAssert(R2SW(-big, 14, 1) == \"-   2147483840.0\", \"negative padded\")\n"
        "  call BJassAssert(R2S(S2R(\"99999999999999999999\")) == \"100000025600000000000.000\", \"scaled\")\n"
        "endfunction\n"));
}

TEST(wc3_jass_real_scale, trig_peaks_stay_inside_the_unit_interval) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local real pi = 3.14159\n"
        "  call BJassAssert(R2I(Cos(pi) * 1000.) == -999, \"cos pi\")\n"
        "  call BJassAssert(R2I(Sin(pi * 1.5) * 1000.) == -999, \"sin three half pi\")\n"
        "  call BJassAssert(R2I(Cos(0.) * 16777216.) == 16777215, \"cos zero\")\n"
        "  call BJassAssert(R2I(Sin(pi / 2.) * 16777216.) == 16777215, \"sin half pi\")\n"
        "  call BJassAssert(R2I(Sin(0.) * 16777216.) == 0, \"sin zero\")\n"
        "endfunction\n"));
}
#endif
