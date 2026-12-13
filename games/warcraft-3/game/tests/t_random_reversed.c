#ifdef BZ_TESTS
/* GetRandomInt and GetRandomReal with reversed bounds, measured in 1.29.2 (#1198,
 * tools/parity/probes/random-reversed.j, five seeds): equal bounds draw nothing; reversed bounds draw once and count
 * |high - low| + 1 values up from the low bound, wrapping past the integer range. Native returned the low bound
 * without drawing. */
#include "test.h"
#include "../g_local.h"
#include "jass/jass.h"

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);

static void rr_direct(void) {
    reset_entities();
    setup_test_world();
    level.setup.direct_random = true;
}

TEST(wc3_random_reversed, reversed_integers_draw_once_up_from_the_low_bound) {
    rr_direct();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetRandomSeed(42)\n"
        "  call BJassAssert(GetRandomInt(10,0) == 17, \"10,0\")\n"
        "  call BJassAssert(GetRandomInt(0,9999) == 1157, \"the case drew once\")\n"
        "  call SetRandomSeed(42)\n"
        "  call BJassAssert(GetRandomInt(100,-100) == 228, \"100,-100\")\n"
        "  call SetRandomSeed(-8675309)\n" /* #1176's sequence: 3,3 then 0,9999 then 3,2 then 0,9999 */
        "  call BJassAssert(GetRandomInt(3,3) == 3, \"3,3\")\n"
        "  call BJassAssert(GetRandomInt(0,9999) == 3780, \"before 3,2\")\n"
        "  call BJassAssert(GetRandomInt(3,2) == 4, \"3,2\")\n"
        "  call BJassAssert(GetRandomInt(0,9999) == 6883, \"after 3,2\")\n"
        "  call SetRandomSeed(-1)\n"
        "  call BJassAssert(GetRandomInt(5,-5) == 9, \"5,-5\")\n"
        "  call SetRandomSeed(7)\n"
        "  call BJassAssert(GetRandomInt(100,-100) == 109, \"seed 7\")\n"
        "  call SetRandomSeed(98765321)\n"
        "  call BJassAssert(GetRandomInt(0,-1) == 1, \"0,-1\")\n"
        "  call SetRandomSeed(42)\n"
        "  call BJassAssert(GetRandomInt(3,3) == 3, \"equal\")\n"
        "  call BJassAssert(GetRandomInt(0,9999) == 6385, \"equal bounds draw nothing\")\n"
        "endfunction\n"));
}

TEST(wc3_random_reversed, reversed_integers_wrap_past_the_integer_range) {
    rr_direct();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetRandomSeed(42)\n"
        "  call BJassAssert(GetRandomInt(1000000000,-1000000000) == -2017839891, \"1e9,-1e9\")\n"
        "  call SetRandomSeed(42)\n"
        "  call BJassAssert(GetRandomInt(2147483647,-2147483647) == 595126569, \"full width\")\n"
        "  call SetRandomSeed(42)\n"
        "  call BJassAssert(GetRandomInt(2147483647,0) == -776178540, \"max,0\")\n"
        "  call SetRandomSeed(-8675309)\n"
        "  call BJassAssert(GetRandomInt(0,-2147483647) == 811933260, \"0,-max\")\n"
        "  call SetRandomSeed(-8675309)\n"
        "  call BJassAssert(GetRandomInt(-2147483647,2147483647) == -523617127, \"ordered full width\")\n"
        "endfunction\n"));
}

/* Reals print as thousandths in the probe: R2I(value * 1000). */
TEST(wc3_random_reversed, reversed_reals_draw_once_up_from_the_low_bound) {
    rr_direct();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetRandomSeed(42)\n"
        "  call BJassAssert(R2I(GetRandomReal(3.0,2.0) * 1000.0) == 3944, \"3,2\")\n"
        "  call BJassAssert(GetRandomInt(0,9999) == 1157, \"the case drew once\")\n"
        "  call SetRandomSeed(-1)\n"
        "  call BJassAssert(R2I(GetRandomReal(10.0,-10.0) * 1000.0) == 13411, \"10,-10\")\n"
        "  call SetRandomSeed(98765321)\n"
        "  call BJassAssert(R2I(GetRandomReal(10.0,-10.0) * 1000.0) == 10616, \"seed 98765321\")\n"
        "  call SetRandomSeed(7)\n"
        "  call BJassAssert(R2I(GetRandomReal(2.0,2.0) * 1000.0) == 2000, \"equal\")\n"
        "  call BJassAssert(GetRandomInt(0,9999) == 461, \"equal bounds draw nothing\")\n"
        "endfunction\n"));
}

/* Outside a direct launch the game's own generator follows the same rule: one draw, counted up from the low bound. */
TEST(wc3_random_reversed, the_game_stream_counts_reversed_bounds_up_too) {
    rr_direct();
    level.setup.direct_random = false;
    G_SeedRandom(5);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  local integer v\n"
        "  local real r\n"
        "  loop\n"
        "    exitwhen i == 200\n"
        "    set v = GetRandomInt(10,0)\n"
        "    call BJassAssert(v >= 10 and v <= 20, \"10..20\")\n"
        "    set r = GetRandomReal(3.0,2.0)\n"
        "    call BJassAssert(r >= 3.0 and r <= 4.0, \"3..4\")\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "  call GetRandomInt(2147483647,-2147483647 - 1) /* the full width: no division by zero */\n"
        "endfunction\n"));
}
#endif
