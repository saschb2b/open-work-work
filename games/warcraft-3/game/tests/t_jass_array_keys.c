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

/* 1.29.2 keeps 32768 elements, common.j's JASS_MAX_ARRAY_SIZE, and drops what a script writes past them
 * (tools/parity/probes/jass-array-limit.j, #2139). Ours kept every element: AMAI 3.8.1 puts a Hero under its rawcode
 * and found it there again, which it never does in 1.29.2. */
TEST(wc3_jass_array_keys, keys_past_the_last_element_read_defaults_and_drop_writes) {
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer array values\n"
        "  unit array units\n"
        "  integer assignments = 0\n"
        "endglobals\n"
        "function RHS takes nothing returns integer\n"
        "  set assignments = assignments + 1\n"
        "  return 7\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local integer array own\n"
        "  set values[32767] = 6\n"
        "  set values[32768] = RHS()\n"
        "  call BJassAssert(assignments == 1, \"a dropped write still evaluates its value\")\n"
        "  call BJassAssert(values[32767] == 6 and values[32768] == 0, \"32767 is the last element\")\n"
        "  call BJassAssert(values[0] == 0, \"a key past the last one names no other element\")\n"
        "  set units[32767] = CreateUnit(Player(0), 'hpea', 0.0, 0.0, 0.0)\n"
        "  set units['Hamg'] = units[32767]\n"
        "  call BJassAssert(units[32767] != null and units['Hamg'] == null, \"a rawcode is no key\")\n"
        "  set own[32767] = 5\n"
        "  set own[32768] = 5\n"
        "  call BJassAssert(own[32767] == 5 and own[32768] == 0, \"a local array ends there too\")\n"
        "endfunction\n"));
}

/* With an index of each player's own, the end counts for each of them by themselves. */
TEST(wc3_jass_array_keys, each_players_own_key_stops_at_the_last_element) {
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer array values\n"
        "endglobals\n"
        "function main takes nothing returns nothing\n"
        "  local integer key = 32767 + GetPlayerId(GetLocalPlayer())\n"
        "  set values[key] = 4\n"
        "  if GetLocalPlayer() == Player(0) then\n"
        "    call BJassAssert(values[key] == 4, \"the last element holds player one's value\")\n"
        "  else\n"
        "    call BJassAssert(values[key] == 0, \"the next key holds nothing\")\n"
        "  endif\n"
        "endfunction\n"));
}
#endif
