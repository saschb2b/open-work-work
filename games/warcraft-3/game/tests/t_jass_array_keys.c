#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_jass_array_keys, negative_script_keys_read_defaults_and_drop_writes) {
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer array values\n"
        "  real array weights\n"
        "  boolean array flags\n"
        "  unit array units\n"
        "  integer assignments = 0\n"
        "endglobals\n"
        "function RHS takes nothing returns integer\n"
        "  set assignments = assignments + 1\n"
        "  return 7\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set values[0] = 3\n"
        "  set values[8192] = 7\n"
        "  set values[-1] = RHS()\n"
        "  call BJassAssert(values[-1] == 0, \"negative write did not create an integer element\")\n"
        "  call BJassAssert(assignments == 1, \"discarded write still evaluates its value\")\n"
        "  call BJassAssert(values[0] == 3 and values[8192] == 7, \"nonnegative sparse keys stay writable\")\n"
        "  call BJassAssert(values[100000] == 0, \"an absent positive integer key gives its default\")\n"
        "  set weights[-1] = 2.5\n"
        "  set flags[-1] = true\n"
        "  set units[-1] = CreateUnit(Player(0), 'hpea', 0.0, 0.0, 0.0)\n"
        "  call BJassAssert(weights[-1] == 0.0 and not flags[-1] and units[-1] == null, \"negative reads use typed defaults\")\n"
        "endfunction\n"));
}
#endif
