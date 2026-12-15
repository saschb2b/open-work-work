#ifdef BZ_TESTS
#include "t_utils.h"

/* #2359. A 50 ms timer reads two distinct hours per server frame, including after a scripted jump. */
TEST(wc3_clock_samples, setup_and_midframe_retarget_advance_at_each_expiry) {
    setup_test_world();
    level.started = level.scriptsStarted = true;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer n = 0\n"
        "  real array sample\n"
        "endglobals\n"
        "function tick takes nothing returns nothing\n"
        "  set n = n + 1\n"
        "  set sample[n] = GetFloatGameState(GAME_STATE_TIME_OF_DAY)\n"
        "  if n == 5 then\n"
        "    call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 12.0)\n"
        "  endif\n"
        "endfunction\n"
        "function verify takes nothing returns nothing\n"
        "  call BJassAssert(n == 6, \"six samples\")\n"
        "  call BJassAssert(RAbsBJ(sample[1] - 17.9025) < 0.00001, \"first sample\")\n"
        "  call BJassAssert(RAbsBJ(sample[2] - 17.905) < 0.00001, \"frame end\")\n"
        "  call BJassAssert(RAbsBJ(sample[5] - 17.9125) < 0.00001, \"before jump\")\n"
        "  call BJassAssert(RAbsBJ(sample[6] - 12.0025) < 0.00001, \"after jump\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call SetFloatGameState(GAME_STATE_TIME_OF_DAY, 17.9)\n"
        "  call TimerStart(CreateTimer(), 0.05, true, function tick)\n"
        "endfunction\n"));
    FOR_LOOP(i, 3) G_RunFrame();
    jass_callbyname(level.vm, "verify", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_FEQ(G_GetTimeOfDay(), 12.0025f, 0.00001f);
}
#endif
