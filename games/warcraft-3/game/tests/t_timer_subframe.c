/*
 * t_timer_subframe.c - a periodic JASS timer shorter than a server frame expires once per period, not once per frame
 * (issue #811). 1.29.2's TimerStart(CreateTimer(), 0.02, true, ...) counted to 1000 in exactly 20 s of game time;
 * G_RunTimers took one FRAMETIME off a timer per frame and fired it at most once, so it ran at 10 Hz.
 * docs/games/warcraft-3/jass-timers.md#periods-shorter-than-a-frame
 */
#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

/* A started map whose scripts already ran, so G_RunFrame simulates (it returns at once before the map starts). */
static void tsf_setup(void) {
    setup_test_world();
    level.started = level.scriptsStarted = true;
}

/* Run `frames` server frames, then the script's `verify`, and report a failed BJassAssert. */
static void tsf_run(uint32_t frames) {
    FOR_LOOP(i, frames) G_RunFrame();
    jass_callbyname(level.vm, "verify", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "JASS: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_timer_subframe, a_periodic_timer_fires_once_for_every_period_that_elapsed) {
    tsf_setup();
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer n20 = 0\n"
        "  integer n30 = 0\n"
        "  integer n250 = 0\n"
        "  integer once = 0\n"
        "endglobals\n"
        "function f20 takes nothing returns nothing\n  set n20 = n20 + 1\nendfunction\n"
        "function f30 takes nothing returns nothing\n  set n30 = n30 + 1\nendfunction\n"
        "function f250 takes nothing returns nothing\n  set n250 = n250 + 1\nendfunction\n"
        "function fonce takes nothing returns nothing\n  set once = once + 1\nendfunction\n"
        "function verify takes nothing returns nothing\n"
        "  call BJassAssert(n20 == 50, \"0.02 s fired \" + I2S(n20) + \" times in 1 s, not 50\")\n"
        "  call BJassAssert(n30 == 33, \"0.03 s fired \" + I2S(n30) + \" times, not floor(1 / 0.03)\")\n"
        "  call BJassAssert(n250 == 4, \"0.25 s fired \" + I2S(n250) + \" times in 1 s, not 4\")\n"
        "  call BJassAssert(once == 1, \"a one-shot shorter than a frame fires once\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call TimerStart(CreateTimer(), 0.02, true, function f20)\n"
        "  call TimerStart(CreateTimer(), 0.03, true, function f30)\n"
        "  call TimerStart(CreateTimer(), 0.25, true, function f250)\n"
        "  call TimerStart(CreateTimer(), 0.01, false, function fonce)\n"
        "endfunction\n"));
    tsf_run(10);
}

TEST(wc3_timer_subframe, expiry_events_fire_for_every_period_too) {
    tsf_setup();
    T_ASSERT(run_test_jass(
        "globals\n  integer n = 0\nendglobals\n"
        "function on_expire takes nothing returns boolean\n  set n = n + 1\n  return false\nendfunction\n"
        "function verify takes nothing returns nothing\n"
        "  call BJassAssert(n == 20, \"the expiry trigger saw \" + I2S(n) + \" of 20 expiries of 0.05 s\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local timer t = CreateTimer()\n"
        "  local trigger tr = CreateTrigger()\n"
        "  call TriggerRegisterTimerExpireEvent(tr, t)\n"
        "  call TriggerAddCondition(tr, Condition(function on_expire))\n"
        "  call TimerStart(t, 0.05, true, null)\n"
        "endfunction\n"));
    tsf_run(10);
}

/* 1.29.2 ran expiries in time order, each at its own moment: a 0.03 s and a 0.05 s timer interleaved
 * a0.03 b0.05 a0.06 a0.09 b0.10 a0.12 b0.15 a0.15 a0.18 b0.20 (the 0.05 s timer, started first, first on the tie),
 * and every 0.02 s expiry saw a TimerGetElapsed of its own. */
TEST(wc3_timer_subframe, expiries_run_in_time_order_each_at_its_own_moment) {
    tsf_setup();
    T_ASSERT(run_test_jass(
        "globals\n  timer ref\n  string order = \"\"\n  integer same = 0\n  real last = -1.0\nendglobals\n"
        "function ta takes nothing returns nothing\n  set order = order + \"a\" + I2S(R2I(TimerGetElapsed(ref) * 1000.0 + 0.5)) + \" \"\nendfunction\n"
        "function tb takes nothing returns nothing\n  set order = order + \"b\" + I2S(R2I(TimerGetElapsed(ref) * 1000.0 + 0.5)) + \" \"\nendfunction\n"
        "function t20 takes nothing returns nothing\n"
        "  if TimerGetElapsed(ref) == last then\n    set same = same + 1\n  endif\n"
        "  set last = TimerGetElapsed(ref)\n"
        "endfunction\n"
        "function verify takes nothing returns nothing\n"
        "  call BJassAssert(order == \"a30 b50 a60 a90 b100 a120 b150 a150 a180 b200 \", \"order: \" + order)\n"
        "  call BJassAssert(same == 0, I2S(same) + \" expiries of 0.02 s saw the elapsed time of the one before\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set ref = CreateTimer()\n"
        "  call TimerStart(ref, 1000.0, false, null)\n"
        "  call TimerStart(CreateTimer(), 0.05, true, function tb)\n"
        "  call TimerStart(CreateTimer(), 0.03, true, function ta)\n"
        "  call TimerStart(CreateTimer(), 0.02, true, function t20)\n"
        "endfunction\n"));
    tsf_run(2);
}

/* A 0.0 s period neither stalls the frame nor stops: it expires once a millisecond, the countdown's step (1.29.2:
 * every 0.1 ms). */
TEST(wc3_timer_subframe, a_zero_period_expires_once_a_millisecond) {
    tsf_setup();
    T_ASSERT(run_test_jass(
        "globals\n  integer n = 0\nendglobals\n"
        "function tick takes nothing returns nothing\n  set n = n + 1\nendfunction\n"
        "function verify takes nothing returns nothing\n"
        "  call BJassAssert(n == 200, \"a 0.0 s timer fired \" + I2S(n) + \" times in 0.2 s, not 200\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call TimerStart(CreateTimer(), 0.0, true, function tick)\n"
        "endfunction\n"));
    tsf_run(2);
}

TEST(wc3_timer_subframe, a_callback_that_pauses_its_timer_ends_the_catch_up) {
    tsf_setup();
    T_ASSERT(run_test_jass(
        "globals\n  integer n = 0\nendglobals\n"
        "function tick takes nothing returns nothing\n"
        "  set n = n + 1\n"
        "  if n == 3 then\n    call PauseTimer(GetExpiredTimer())\n  endif\n"
        "endfunction\n"
        "function verify takes nothing returns nothing\n"
        "  call BJassAssert(n == 3, \"a 0.01 s timer paused at its third expiry fired \" + I2S(n) + \" times\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call TimerStart(CreateTimer(), 0.01, true, function tick)\n"
        "endfunction\n"));
    tsf_run(1);
}
#endif
