/*
 * t_periodic_timer_elapsed.c -- TimerGetElapsed in a periodic timer's expiry reads the whole timeout (#1796). 1.29.2
 * measured with tools/parity/probes/moon-well.j: a 0.5 s periodic timer's callback read 0.500 on every one of 82
 * expiries. Ours re-armed the timer before its callback ran and read 0.000. Between expiries the elapsed time counts
 * up from 0 as before.
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

TEST(wc3_periodic_timer_elapsed, a_periodic_expiry_reads_the_timeout) {
    setup_test_world();
    level.started = level.scriptsStarted = true;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  timer pte_t = null\n"
        "  integer pte_expiries = 0\n"
        "  integer pte_triggers = 0\n"
        "endglobals\n"
        "function PTE_Callback takes nothing returns nothing\n"
        "  set pte_expiries = pte_expiries + 1\n"
        "  call BJassAssert(TimerGetElapsed(GetExpiredTimer()) == 0.5, \"the callback reads the timeout, 0.5\")\n"
        "endfunction\n"
        "function PTE_Trigger takes nothing returns nothing\n"
        "  set pte_triggers = pte_triggers + 1\n"
        "  call BJassAssert(TimerGetElapsed(pte_t) == 0.5, \"an expiry trigger reads it too\")\n"
        "endfunction\n"
        "function verify takes nothing returns nothing\n"
        "  call BJassAssert(pte_expiries == 2 and pte_triggers == 2, \"expired \" + I2S(pte_expiries) + \" times, not 2\")\n"
        "  call BJassAssert(TimerGetElapsed(pte_t) < 0.5, \"between expiries it counts up from 0\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  set pte_t = CreateTimer()\n"
        "  call TriggerRegisterTimerExpireEvent(t, pte_t)\n"
        "  call TriggerAddAction(t, function PTE_Trigger)\n"
        "  call TimerStart(pte_t, 0.5, true, function PTE_Callback)\n"
        "  call BJassAssert(TimerGetElapsed(pte_t) == 0.0, \"a timer just started reads 0\")\n"
        "endfunction\n"));
    FOR_LOOP(i, 11) G_RunFrame(); /* 1.1 s at 0.1 s frames: two expiries */
    jass_runevents(level.vm);
    jass_callbyname(level.vm, "verify", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "JASS: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

#endif
