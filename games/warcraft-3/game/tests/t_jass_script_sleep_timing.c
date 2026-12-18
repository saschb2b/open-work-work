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
        "  call CheckSleep(0.0, 100)\n"
        "  call CheckSleep(-1.0, 100)\n"
        "  call CheckSleep(0.001, 100)\n"
        "  call CheckSleep(0.01, 100)\n"
        "  call CheckSleep(0.02, 100)\n"
        "  call CheckSleep(0.05, 100)\n"
        "  call CheckSleep(0.099, 100)\n"
        "  call CheckSleep(0.100, 200)\n"
        "  call CheckSleep(0.101, 200)\n"
        "  call CheckSleep(0.15, 200)\n"
        "  call CheckSleep(0.25, 300)\n"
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
    run_sleep_frames(120);
    if (!jass_rterror_pending(level.vm)) jass_callbyname(level.vm, "Verify", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* Queued frame events run in G_RunEvents with level.timer_at == 0. Sub-millisecond and
 * speed-scaled delays must round up rather than truncating onto the earlier script turn. */
static void jst_check_event_wait(uint32_t speed, uint32_t fire_frames, char const *delay, uint32_t expected_ms) {
    char script[1536];
    setup_test_world();
    level.started = level.scriptsStarted = true;
    level.setup.speed = speed;
    snprintf(script, sizeof(script),
        "globals\n"
        "  timer clock = CreateTimer()\n"
        "  integer ran = 0\n"
        "endglobals\n"
        "function OnEvent takes nothing returns nothing\n"
        "  local real before = TimerGetElapsed(clock)\n"
        "  call TriggerSleepAction(%s)\n"
        "  call BJassAssert(R2I((TimerGetElapsed(clock) - before) * 1000.0 + 0.5) == %u, R2S(TimerGetElapsed(clock) - before))\n"
        "  set ran = ran + 1\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TimerStart(clock, 100.0, false, null)\n"
        "  call TriggerRegisterGameEvent(t, EVENT_GAME_LOADED)\n"
        "  call TriggerAddAction(t, function OnEvent)\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(ran == 1, I2S(ran))\n"
        "endfunction\n", delay, expected_ms);
    T_ASSERT(run_test_jass(script));
    FOR_LOOP(i, fire_frames - 1) {
        level.time += FRAMETIME;
        globals.RunFrame();
    }
    G_PublishEvent(NULL, EVENT_GAME_LOADED);
    FOR_LOOP(i, 5) {
        level.time += FRAMETIME;
        globals.RunFrame();
        if (jass_rterror_pending(level.vm)) break;
    }
    if (!jass_rterror_pending(level.vm)) jass_callbyname(level.vm, "Verify", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "JASS event sleep: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_jass_script_sleep_timing, event_trigger_submillisecond_wait_rounds_up_fast) {
    /* Fast (100 ms turn): 0.1005 s at t=0.500 crosses the 0.600 turn and wakes at 0.700. */
    jst_check_event_wait(2, 5, "0.1005", 200);
}

TEST(wc3_jass_script_sleep_timing, event_trigger_scaled_wait_rounds_up_normal) {
    /* Normal (80 ms turn): 0.101 s scales to 80.8 ms at t=0.400 and must wake at 0.560, not 0.480. */
    jst_check_event_wait(1, 4, "0.101", 160);
}

TEST(wc3_jass_script_sleep_timing, event_trigger_scaled_wait_rounds_up_slow) {
    /* Slow (60 ms turn): 0.101 s scales to 60.6 ms at t=0.300 and must wake at 0.420, not 0.360. */
    jst_check_event_wait(0, 3, "0.101", 120);
}

/* Exercise Blizzard.j's PolledWait loop over the measured 1.29.2 probe durations. */
TEST(wc3_jass_script_sleep_timing, polled_wait_matches_retail_cadence) {
    T_ASSERT(run_test_jass(
        "globals\n"
        "  timer clock = null\n"
        "  boolean done = false\n"
        "endglobals\n"
        "function TestPolledWait takes real duration returns nothing\n"
        "  local timer t\n"
        "  local real rem\n"
        "  if duration > 0.0 then\n"
        "    set t = CreateTimer()\n"
        "    call TimerStart(t, duration, false, null)\n"
        "    loop\n"
        "      set rem = TimerGetRemaining(t)\n"
        "      exitwhen rem <= 0.0\n"
        "      if rem > 2.0 then\n"
        "        call TriggerSleepAction(0.1 * rem)\n"
        "      else\n"
        "        call TriggerSleepAction(0.10)\n"
        "      endif\n"
        "    endloop\n"
        "    call DestroyTimer(t)\n"
        "  endif\n"
        "endfunction\n"
        "function CheckPolled takes real delay, integer millis returns nothing\n"
        "  local real before = TimerGetElapsed(clock)\n"
        "  call TestPolledWait(delay)\n"
        "  call BJassAssert(R2I((TimerGetElapsed(clock) - before) * 1000.0 + 0.5) == millis, R2S(delay))\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set clock = CreateTimer()\n"
        "  call TimerStart(clock, 100.0, false, null)\n"
        "  call TriggerSleepAction(0.0)\n"
        "  call CheckPolled(0.0, 0)\n"
        "  call CheckPolled(-1.0, 0)\n"
        "  call CheckPolled(0.01, 200)\n"
        "  call CheckPolled(0.1, 200)\n"
        "  call CheckPolled(0.5, 600)\n"
        "  call CheckPolled(1.0, 1000)\n"
        "  set done = true\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(done, \"all polled waits ran\")\n"
        "endfunction\n"));
    run_sleep_frames(25);
    if (!jass_rterror_pending(level.vm)) jass_callbyname(level.vm, "Verify", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "JASS polled wait: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}
#endif
