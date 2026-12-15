#ifdef BZ_TESTS
#include "t_utils.h"

/* Advance the game clock and the timers before dispatching that frame's sleeping scripts. */
static void run_sleep_frames(uint32_t count) {
    FOR_LOOP(i, count) {
        level.time += FRAMETIME;
        G_RunTimers();
        jass_runevents(level.vm);
        if (!jass_rterror_pending(level.vm)) jass_runevents(level.vm);
        if (jass_rterror_pending(level.vm)) {
            fprintf(stderr, "JASS sleep: %s\n", jass_rterror_message(level.vm));
            break;
        }
    }
}

TEST(wc3_jass_script_sleep_timing, timer_sleep_uses_the_expiry_offset_inside_the_frame) {
    T_ASSERT(run_test_jass(
        "globals\n"
        "  timer clock = null\n"
        "  integer resumed = 0\n"
        "endglobals\n"
        "function WaitAt337 takes nothing returns nothing\n"
        "  call TriggerSleepAction(0.050)\n"
        "  call BJassAssert(TimerGetElapsed(clock) == 0.4, \"0.337 + 0.050 resumes at 0.400\")\n"
        "  call TriggerSleepAction(0.0)\n"
        "  call BJassAssert(TimerGetElapsed(clock) == 0.5, \"a resumed thread yields beyond the current clock\")\n"
        "  set resumed = resumed + 1\n"
        "endfunction\n"
        "function WaitAt375 takes nothing returns nothing\n"
        "  call TriggerSleepAction(0.033)\n"
        "  call BJassAssert(TimerGetElapsed(clock) == 0.5, \"0.375 + 0.033 resumes at 0.500\")\n"
        "  set resumed = resumed + 1\n"
        "endfunction\n"
        "function AtBoundary takes nothing returns nothing\n"
        "  call TriggerSleepAction(0.100)\n"
        "  call BJassAssert(TimerGetElapsed(clock) == 0.4, \"timer at 0.300 with 0.100 sleep resumes at 0.400\")\n"
        "  set resumed = resumed + 1\n"
        "endfunction\n"
        "function AtBoundaryNegative takes nothing returns nothing\n"
        "  call TriggerSleepAction(-1.0)\n"
        "  call BJassAssert(TimerGetElapsed(clock) == 0.4, \"negative sleep at a frame boundary waits a frame\")\n"
        "  set resumed = resumed + 1\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(resumed == 4, \"all timer sleepers resumed\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set clock = CreateTimer()\n"
        "  call TimerStart(clock, 100.0, false, null)\n"
        "  call TimerStart(CreateTimer(), 0.337, false, function WaitAt337)\n"
        "  call TimerStart(CreateTimer(), 0.375, false, function WaitAt375)\n"
        "  call TimerStart(CreateTimer(), 0.300, false, function AtBoundary)\n"
        "  call TimerStart(CreateTimer(), 0.300, false, function AtBoundaryNegative)\n"
        "endfunction\n"));
    run_sleep_frames(6);
    if (!jass_rterror_pending(level.vm)) jass_callbyname(level.vm, "Verify", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_jass_script_sleep_timing, repeated_exact_waits_keep_the_retail_cadence) {
    T_ASSERT(run_test_jass(
        "globals\n"
        "  timer clock = null\n"
        "  boolean done = false\n"
        "endglobals\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(done, \"all sleep checks ran\")\n"
        "endfunction\n"
        "function CheckSleep takes real delay, integer millis returns nothing\n"
        "  local real before = TimerGetElapsed(clock)\n"
        "  call TriggerSleepAction(delay)\n"
        "  call BJassAssert(R2I((TimerGetElapsed(clock) - before) * 1000.0 + 0.5) == millis, R2S(delay))\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local real before\n"
        "  local integer i = 0\n"
        "  set clock = CreateTimer()\n"
        "  call TimerStart(clock, 100.0, false, null)\n"
        "  call CheckSleep(0.0, 100)\n"
        "  call CheckSleep(-1.0, 100)\n"
        "  call CheckSleep(0.02, 100)\n"
        "  call CheckSleep(0.099, 100)\n"
        "  call CheckSleep(0.100, 200)\n"
        "  call CheckSleep(0.101, 200)\n"
        "  call CheckSleep(0.5, 600)\n"
        "  set before = TimerGetElapsed(clock)\n"
        "  loop\n"
        "    exitwhen i == 8\n"
        "    call TriggerSleepAction(1.0)\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "  call BJassAssert(TimerGetElapsed(clock) - before == 8.8, \"eight 1.0 second waits take 8.8 seconds\")\n"
        "  set done = true\n"
        "endfunction\n"));
    run_sleep_frames(110);
    if (!jass_rterror_pending(level.vm)) jass_callbyname(level.vm, "Verify", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}
#endif
