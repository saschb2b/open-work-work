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

/* Retail 1.29.2: TriggerExecute children and synchronous event actions started from a resumed
 * thread share the caller's script-turn phase and wake together in sleep order (1, 2, 4, 3). */
static void jso_check_trigger_and_event(char const *delay, uint32_t expected_step_ms) {
    char script[2560];
    setup_test_world();
    level.started = level.scriptsStarted = true;
    level.setup.speed = 2;
    snprintf(script, sizeof(script),
        "globals\n"
        " real delay = %s\n"
        " integer seq = 0\n"
        " timer clock = CreateTimer()\n"
        " real start_at = 0.0\n"
        " real wake1 = 0.0\n"
        " real wake2 = 0.0\n"
        " trigger t1 = CreateTrigger()\n"
        " trigger t2 = CreateTrigger()\n"
        " trigger ev = CreateTrigger()\n"
        " unit u = null\n"
        "endglobals\n"
        "function Child takes integer id returns nothing\n"
        " call TriggerSleepAction(delay)\n"
        " if id == 1 then\n"
        "  set wake1 = TimerGetElapsed(clock)\n"
        "  call BJassAssert(R2I((wake1 - start_at) * 1000.0 + 0.5) == %u, R2S(wake1 - start_at))\n"
        " endif\n"
        " call BJassAssert(wake1 == TimerGetElapsed(clock), \"same first wake\")\n"
        " set seq = seq * 10 + id\n"
        " call TriggerSleepAction(delay)\n"
        " if id == 1 then\n"
        "  set wake2 = TimerGetElapsed(clock)\n"
        "  call BJassAssert(R2I((wake2 - wake1) * 1000.0 + 0.5) == %u, R2S(wake2 - wake1))\n"
        " endif\n"
        " call BJassAssert(wake2 == TimerGetElapsed(clock), \"same second wake\")\n"
        " set seq = seq * 10 + id\n"
        "endfunction\n"
        "function Act1 takes nothing returns nothing\n"
        " call Child(1)\n"
        "endfunction\n"
        "function Act2 takes nothing returns nothing\n"
        " call Child(2)\n"
        "endfunction\n"
        "function EvAct takes nothing returns nothing\n"
        " call Child(4)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        " call TimerStart(clock, 100.0, false, null)\n"
        " set u = CreateUnit(Player(0), 'hfoo', 0.0, 0.0, 0.0)\n"
        " call TriggerAddAction(t1, function Act1)\n"
        " call TriggerAddAction(t2, function Act2)\n"
        " call TriggerRegisterUnitEvent(ev, u, EVENT_UNIT_ISSUED_ORDER)\n"
        " call TriggerAddAction(ev, function EvAct)\n"
        " call TriggerSleepAction(0.1)\n"
        " set start_at = TimerGetElapsed(clock)\n"
        " call TriggerExecute(t1)\n"
        " call TriggerExecute(t2)\n"
        " call IssueImmediateOrder(u, \"stop\")\n"
        " call Child(3)\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        " call BJassAssert(seq == 12431243, I2S(seq))\n"
        "endfunction\n", delay, expected_step_ms, expected_step_ms);
    T_ASSERT(run_test_jass(script));
    FOR_LOOP(i, 16) {
        level.time += FRAMETIME;
        globals.RunFrame();
        if (jass_rterror_pending(level.vm)) break;
    }
    if (!jass_rterror_pending(level.vm)) jass_callbyname(level.vm, "Verify", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "sleep order: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_jass_sleep_order, trigger_execute_and_sync_event_share_resumed_phase_100ms) {
    jso_check_trigger_and_event("0.10", 200);
}

TEST(wc3_jass_sleep_order, trigger_execute_and_sync_event_share_resumed_phase_500ms) {
    jso_check_trigger_and_event("0.50", 600);
}

TEST(wc3_jass_sleep_order, trigger_execute_wait_keeps_resumed_phase) {
    setup_test_world();
    level.started = level.scriptsStarted = true;
    level.setup.speed = 2;
    T_ASSERT(run_test_jass(
        "globals\n"
        " timer clock = CreateTimer()\n"
        " trigger seq_trig = CreateTrigger()\n"
        " real start_at = 0.0\n"
        " integer stage = 0\n"
        "endglobals\n"
        "function Step1 takes nothing returns nothing\n"
        " call TriggerSleepAction(0.10)\n"
        " call BJassAssert(R2I((TimerGetElapsed(clock) - start_at) * 1000.0 + 0.5) == 200, R2S(TimerGetElapsed(clock) - start_at))\n"
        " set stage = stage * 10 + 1\n"
        "endfunction\n"
        "function Step2 takes nothing returns nothing\n"
        " call TriggerSleepAction(0.10)\n"
        " call BJassAssert(R2I((TimerGetElapsed(clock) - start_at) * 1000.0 + 0.5) == 400, R2S(TimerGetElapsed(clock) - start_at))\n"
        " set stage = stage * 10 + 2\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        " call TimerStart(clock, 100.0, false, null)\n"
        " call TriggerAddAction(seq_trig, function Step1)\n"
        " call TriggerAddAction(seq_trig, function Step2)\n"
        " call TriggerSleepAction(0.1)\n"
        " set start_at = TimerGetElapsed(clock)\n"
        " call TriggerExecuteWait(seq_trig)\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        " call BJassAssert(stage == 12, I2S(stage))\n"
        "endfunction\n"));
    FOR_LOOP(i, 8) {
        level.time += FRAMETIME;
        globals.RunFrame();
        if (jass_rterror_pending(level.vm)) break;
    }
    if (!jass_rterror_pending(level.vm)) jass_callbyname(level.vm, "Verify", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "sleep order wait: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}
#endif
