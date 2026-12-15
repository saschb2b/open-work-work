#ifdef BZ_TESTS
#include "t_utils.h"

/* Two ExecuteFunc children sleep before their resumed caller. Check both the tie and the next yield. */
static void jso_check(char const *delay) {
    char script[2048];
    snprintf(script, sizeof(script),
        "globals\n"
        " real delay = %s\n"
        " integer seq = 0\n"
        " timer clock = null\n"
        " real at = 0.0\n"
        "endglobals\n"
        "function Child takes integer id returns nothing\n"
        " call TriggerSleepAction(delay)\n"
        " if id == 1 then\n"
        "  set at = TimerGetElapsed(clock)\n"
        " endif\n"
        " call BJassAssert(at == TimerGetElapsed(clock), \"same first wake\")\n"
        " set seq = seq * 10 + id\n"
        " call TriggerSleepAction(delay)\n"
        " if id == 1 then\n"
        "  set at = TimerGetElapsed(clock)\n"
        " endif\n"
        " call BJassAssert(at == TimerGetElapsed(clock), \"same second wake\")\n"
        " set seq = seq * 10 + id\n"
        "endfunction\n"
        "function One takes nothing returns nothing\n"
        " call Child(1)\n"
        "endfunction\n"
        "function Two takes nothing returns nothing\n"
        " call Child(2)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        " set clock = CreateTimer()\n"
        " call TimerStart(clock, 100.0, false, null)\n"
        " call TriggerSleepAction(0.1)\n"
        " call ExecuteFunc(\"One\")\n"
        " call ExecuteFunc(\"Two\")\n"
        " call Child(3)\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        " call BJassAssert(seq == 123123, I2S(seq))\n"
        "endfunction\n", delay);
    T_ASSERT(run_test_jass(script));
    FOR_LOOP(i, 6) {
        level.time += FRAMETIME;
        G_RunTimers();
        jass_runevents(level.vm);
        if (jass_rterror_pending(level.vm)) break;
    }
    if (!jass_rterror_pending(level.vm)) jass_callbyname(level.vm, "Verify", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "%s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_jass_sleep_order, fractional_waits_resume_in_sleep_order) { jso_check("0.05"); }
TEST(wc3_jass_sleep_order, whole_waits_share_the_resumed_phase) { jso_check("0.10"); }

TEST(wc3_jass_sleep_order, independent_long_wait_keeps_its_deadline) {
    T_ASSERT(run_test_jass(
        "globals\n"
        " integer seq = 0\n"
        "endglobals\n"
        "function LongWait takes nothing returns nothing\n"
        " call TriggerSleepAction(6.0)\n"
        " set seq = seq * 10 + 3\n"
        "endfunction\n"
        "function ShortWait takes nothing returns nothing\n"
        " call TriggerSleepAction(0.05)\n"
        " set seq = seq * 10 + 1\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        " call TriggerSleepAction(0.1)\n"
        " call ExecuteFunc(\"LongWait\")\n"
        " call ExecuteFunc(\"ShortWait\")\n"
        " call TriggerSleepAction(0.05)\n"
        " set seq = seq * 10 + 2\n"
        "endfunction\n"
        "function Early takes nothing returns nothing\n"
        " call BJassAssert(seq == 12, I2S(seq))\n"
        "endfunction\n"
        "function Late takes nothing returns nothing\n"
        " call BJassAssert(seq == 123, I2S(seq))\n"
        "endfunction\n"));
    FOR_LOOP(i, 60) {
        level.time += FRAMETIME;
        jass_runevents(level.vm);
    }
    jass_callbyname(level.vm, "Early", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    level.time += 2 * FRAMETIME;
    jass_runevents(level.vm);
    jass_callbyname(level.vm, "Late", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}
#endif
