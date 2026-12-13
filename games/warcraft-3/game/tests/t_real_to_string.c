#ifdef BZ_TESTS
/* R2S and R2SW print what 1.29.2 printed on probe r2s.w3m (2026-12-13): three decimals for R2S, at least one for
 * R2SW, halves rounded away from zero, the decimals counted in float, and R2SW's width padding put after the sign
 * until the integer digits and the requested decimals fill it. Pokemon Defense writes its wave countdown with
 * R2SW(t,3,0), which 1.29.2 shows as "53.0" and we showed as "53"; R2S printed six decimals (#920). */
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

TEST(wc3_real_to_string, r2s_and_r2sw_print_as_1_29_2) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(R2S(53.0) == \"53.000\", \"R2S 53\")\n"
        "  call BJassAssert(R2S(-1.5) == \"-1.500\", \"R2S -1.5\")\n"
        "  call BJassAssert(R2S(0.0001) == \"0.000\", \"R2S 0.0001\")\n"
        "  call BJassAssert(R2S(1234567.0) == \"1234567.000\", \"R2S 1234567\")\n"
        "  call BJassAssert(R2S(0.0005) == \"0.001\", \"R2S 0.0005\")\n"
        "  call BJassAssert(R2SW(53.0, 3, 0) == \" 53.0\", \"R2SW 53,3,0\")\n"
        "  call BJassAssert(R2SW(53.0, 0, 0) == \"53.0\", \"R2SW 53,0,0\")\n"
        "  call BJassAssert(R2SW(2.5, 0, 0) == \"3.0\", \"R2SW 2.5,0,0\")\n"
        "  call BJassAssert(R2SW(53.25, 0, 1) == \"53.3\", \"R2SW 53.25,0,1\")\n"
        "  call BJassAssert(R2SW(53.25, 0, 2) == \"53.25\", \"R2SW 53.25,0,2\")\n"
        "  call BJassAssert(R2SW(53.25, 8, 2) == \"    53.25\", \"R2SW 53.25,8,2\")\n"
        "  call BJassAssert(R2SW(-0.5, 5, 0) == \"-    1.0\", \"R2SW -0.5,5,0\")\n"
        "  call BJassAssert(R2SW(1.23456, 0, 4) == \"1.2346\", \"R2SW 1.23456,0,4\")\n"
        "  call BJassAssert(R2SW(53.0, 0, -1) == \"53.0\", \"R2SW 53,0,-1\")\n"
        "  call BJassAssert(R2SW(1.2345678, 0, 9) == \"1.234567760\", \"R2SW 1.2345678,0,9\")\n"
        "  call BJassAssert(R2SW(0.96, 1, 0) == \"1.0\", \"R2SW 0.96,1,0\")\n"
        "endfunction\n"));
}
#endif
