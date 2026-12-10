#ifdef BZ_TESTS
/* Retail JASS evaluates unwritten primitive array slots (integer, real, boolean)
 * and uninitialized primitive globals to 0 / 0.0 / false. Returning NULL and
 * treating NULL == 0 as false caused linked-list loops like MoveSpeedX's
 * `local integer i = next[0]; loop exitwhen i == 0; set i = next[i]; endloop`
 * to spin until the op limit on every timer tick. */
#include "test.h"
#include "../g_local.h"

bool run_test_jass(cstring_t src);
void reset_entities(void);
void setup_test_world(void);

TEST(wc3_jass_array_defaults, unwritten_primitive_arrays_and_globals_equal_zero) {
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer array next_idx\n"
        "  real array speeds\n"
        "  boolean array flags\n"
        "  string array labels\n"
        "  unit array units\n"
        "  integer uninit_i\n"
        "  real uninit_r\n"
        "  boolean uninit_b\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  local integer p = next_idx[0]\n"
        "  local real r = speeds[4]\n"
        "  local boolean b = flags[7]\n"
        "  local integer steps = 0\n"
        "  call BJassAssert(p == 0, \"unwritten integer array slot must equal 0\")\n"
        "  call BJassAssert(next_idx[9] == 0, \"direct integer array read must equal 0\")\n"
        "  call BJassAssert(p != 1, \"unwritten integer array slot must not equal 1\")\n"
        "  call BJassAssert(r == 0.0, \"unwritten real array slot must equal 0.0\")\n"
        "  call BJassAssert(speeds[2] == 0, \"unwritten real array slot must equal integer 0\")\n"
        "  call BJassAssert(b == false and not flags[3], \"unwritten boolean array slot must be false\")\n"
        "  call BJassAssert(labels[0] == null, \"unwritten string array slot remains null\")\n"
        "  call BJassAssert(units[0] == null, \"unwritten unit array slot remains null\")\n"
        "  call BJassAssert(uninit_i == 0 and uninit_i != 1, \"uninitialized global integer equals 0\")\n"
        "  call BJassAssert(uninit_r == 0.0 and uninit_r != 1.0, \"uninitialized global real equals 0.0\")\n"
        "  call BJassAssert(uninit_b == false and not uninit_b, \"uninitialized global boolean equals false\")\n"
        "  loop\n"
        "    exitwhen p == 0\n"
        "    set steps = steps + 1\n"
        "    set p = next_idx[p]\n"
        "  endloop\n"
        "  call BJassAssert(steps == 0, \"empty linked-list loop must exit immediately\")\n"
        "endfunction\n"));
}
#endif
