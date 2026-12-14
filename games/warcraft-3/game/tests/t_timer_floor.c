/*
 * t_timer_floor.c - a JASS timer counts in tenths of a millisecond, 1.29.2's period floor (#879): a 0.0 s and a
 * 0.00005 s periodic timer each expired 10002 times in 1 s there, the same as a 0.0001 s one. Counting whole
 * milliseconds fired them 1000 times a second. docs/games/warcraft-3/jass-timers.md#measured-in-1292
 */
#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);
bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

/* A started map whose scripts already ran, so G_RunFrame simulates. */
static void tfl_setup(void) {
    setup_test_world();
    level.started = level.scriptsStarted = true;
}

/* Run `frames` server frames, then the script's `verify`, and report a failed BJassAssert. */
static void tfl_run(uint32_t frames) {
    FOR_LOOP(i, frames) G_RunFrame();
    jass_callbyname(level.vm, "verify", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "JASS: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* 0.0 s and 0.00005 s are floored to 0.1 ms, 0.0001 s is it, and 0.0005 s keeps its own period: in 0.2 s they expire
 * 2000, 2000, 2000 and 400 times. */
TEST(wc3_timer_floor, periods_are_floored_at_a_tenth_of_a_millisecond) {
    tfl_setup();
    T_ASSERT(run_test_jass(
        "globals\n  integer a = 0\n  integer b = 0\n  integer c = 0\n  integer d = 0\nendglobals\n"
        "function ta takes nothing returns nothing\n  set a = a + 1\nendfunction\n"
        "function tb takes nothing returns nothing\n  set b = b + 1\nendfunction\n"
        "function tc takes nothing returns nothing\n  set c = c + 1\nendfunction\n"
        "function td takes nothing returns nothing\n  set d = d + 1\nendfunction\n"
        "function verify takes nothing returns nothing\n"
        "  call BJassAssert(a == 2000, \"a 0.0 s timer fired \" + I2S(a) + \" times in 0.2 s, not 2000\")\n"
        "  call BJassAssert(b == 2000, \"a 0.00005 s timer fired \" + I2S(b) + \" times in 0.2 s, not 2000\")\n"
        "  call BJassAssert(c == 2000, \"a 0.0001 s timer fired \" + I2S(c) + \" times in 0.2 s, not 2000\")\n"
        "  call BJassAssert(d == 400, \"a 0.0005 s timer fired \" + I2S(d) + \" times in 0.2 s, not 400\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call TimerStart(CreateTimer(), 0.0, true, function ta)\n"
        "  call TimerStart(CreateTimer(), 0.00005, true, function tb)\n"
        "  call TimerStart(CreateTimer(), 0.0001, true, function tc)\n"
        "  call TimerStart(CreateTimer(), 0.0005, true, function td)\n"
        "endfunction\n"));
    tfl_run(2);
}

/* A timer of 999999 s, longer than 32 bits of tenths of a millisecond hold, keeps its timeout and remaining time. */
TEST(wc3_timer_floor, a_long_timer_keeps_its_time) {
    tfl_setup();
    T_ASSERT(run_test_jass(
        "globals\n  timer t = null\nendglobals\n"
        "function verify takes nothing returns nothing\n"
        "  call BJassAssert(TimerGetTimeout(t) == 999999.0, \"timeout \" + R2S(TimerGetTimeout(t)))\n"
        "  call BJassAssert(TimerGetRemaining(t) > 999998.7, \"remaining \" + R2S(TimerGetRemaining(t)))\n"
        "  call BJassAssert(TimerGetElapsed(t) > 0.19 and TimerGetElapsed(t) < 0.21, \"elapsed \" + R2S(TimerGetElapsed(t)))\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set t = CreateTimer()\n"
        "  call TimerStart(t, 999999.0, false, null)\n"
        "endfunction\n"));
    tfl_run(2);
}

/* A save keeps a timer's remaining tenths of a millisecond: 0.0003 s left loads as 0.0003 s left. */
TEST(wc3_timer_floor, a_save_keeps_tenths_of_a_millisecond) {
    cstring_t filename = Test_TempPath("wc3-timer-floor.bin");
    gtimer_t *timer;
    T_ASSERT(level.map_path[0]);
    T_ASSERT((timer = G_AllocJassTimer()) != NULL);
    G_TimerStart(timer, G_TimerTicks(0.0003f), false, NULL);
    T_EQ(G_TimerRemaining(timer), 3u);
    T_ASSERT(WriteGame(filename));
    timer->remaining = 0; timer->running = false;
    T_ASSERT(ReadGame(filename));
    timer = &level.timers[level.num_timers - 1];
    T_ASSERT(timer->running);
    T_EQ(G_TimerRemaining(timer), 3u);
    remove(filename);
}
#endif
