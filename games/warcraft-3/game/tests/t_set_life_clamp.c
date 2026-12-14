/*
 * t_set_life_clamp.c -- SetUnitState(u, UNIT_STATE_LIFE, v) above the maximum stores the maximum (#1795). 1.29.2
 * measured with tools/parity/probes/moon-well.j: a Druid of the Claw (max 430) set to 10000 reads back 430. Ours kept
 * 10000, so maps that "fully heal" with a large constant left units above their maximum.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

TEST(wc3_set_life_clamp, life_above_the_maximum_stores_the_maximum) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        "  call SetUnitState(u, UNIT_STATE_MAX_LIFE, 430.0)\n"
        "  call SetUnitState(u, UNIT_STATE_LIFE, 100.0)\n"
        "  call BJassAssert(GetUnitState(u, UNIT_STATE_LIFE) == 100.0, \"a life below the maximum is kept\")\n"
        "  call SetUnitState(u, UNIT_STATE_LIFE, 10000.0)\n"
        "  call BJassAssert(GetUnitState(u, UNIT_STATE_LIFE) == 430.0, \"10000 stores the maximum, 430\")\n"
        "endfunction\n"));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

#endif
