#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_jass_trigger_execute_natives, direct_execution_counts_without_evaluating_conditions) {
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer evaluated = 0\n"
        "  integer executed = 0\n"
        "endglobals\n"
        "function Cond takes nothing returns boolean\n"
        "  set evaluated = evaluated + 1\n"
        "  return false\n"
        "endfunction\n"
        "function Action takes nothing returns nothing\n"
        "  set executed = executed + 1\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  local trigger empty = CreateTrigger()\n"
        "  call TriggerAddCondition(t, Condition(function Cond))\n"
        "  call TriggerAddAction(t, function Action)\n"
        "  call BJassAssert(TriggerEvaluate(empty), \"empty trigger evaluates true\")\n"
        "  call BJassAssert(GetTriggerEvalCount(empty) == 0, \"empty evaluation is not counted\")\n"
        "  call TriggerExecute(empty)\n"
        "  call TriggerExecuteWait(empty)\n"
        "  call BJassAssert(GetTriggerEvalCount(empty) == 2 and GetTriggerExecCount(empty) == 2, \"empty dispatches count\")\n"
        "  call BJassAssert(not TriggerEvaluate(t) and evaluated == 1, \"explicit evaluation runs the condition\")\n"
        "  call BJassAssert(GetTriggerEvalCount(t) == 0 and GetTriggerExecCount(t) == 0, \"evaluation is not counted\")\n"
        "  call TriggerExecute(t)\n"
        "  call BJassAssert(evaluated == 1 and executed == 1, \"direct execute runs only actions\")\n"
        "  call BJassAssert(GetTriggerEvalCount(t) == 1, \"direct execute increments evaluation count\")\n"
        "  call BJassAssert(GetTriggerExecCount(t) == 1, \"direct execute increments execution count\")\n"
        "endfunction\n"));
}

TEST(wc3_jass_trigger_execute_natives, disabled_and_reset_triggers_run_but_destroyed_triggers_do_not) {
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer actions = 0\n"
        "  integer conditions = 0\n"
        "endglobals\n"
        "function Cond takes nothing returns boolean\n"
        "  set conditions = conditions + 1\n"
        "  return false\n"
        "endfunction\n"
        "function Act takes nothing returns nothing\n"
        "  set actions = actions + 1\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerAddCondition(t, Condition(function Cond))\n"
        "  call TriggerAddAction(t, function Act)\n"
        "  call DisableTrigger(t)\n"
        "  call BJassAssert(not TriggerEvaluate(t) and conditions == 1, \"disabled trigger can be evaluated\")\n"
        "  call TriggerExecute(t)\n"
        "  call BJassAssert(actions == 1, \"disabled trigger can be executed\")\n"
        "  call ResetTrigger(t)\n"
        "  call BJassAssert(GetTriggerEvalCount(t) == 0 and GetTriggerExecCount(t) == 0, \"reset clears both counts\")\n"
        "  call TriggerExecute(t)\n"
        "  call BJassAssert(actions == 2, \"reset trigger keeps its action\")\n"
        "  call DestroyTrigger(t)\n"
        "  call TriggerExecute(t)\n"
        "  call TriggerExecuteWait(t)\n"
        "  call BJassAssert(actions == 2, \"destroyed trigger does not execute\")\n"
        "  call BJassAssert(GetTriggerEvalCount(t) == 0 and GetTriggerExecCount(t) == 0, \"destroyed trigger counts read zero\")\n"
        "endfunction\n"));
}

static void pump_trigger_action_frames(uint32_t count) {
    FOR_LOOP(i, count) {
        level.time += FRAMETIME;
        jass_runevents(level.vm);
        if (jass_rterror_pending(level.vm)) break;
    }
}

TEST(wc3_jass_trigger_execute_natives, execute_wait_runs_a_saveable_sequence_without_blocking_its_caller) {
    cstring_t path = Test_TempPath("wc3-trigger-execute-wait.sav");
    bool const loaded = run_test_jass(
        "globals\n"
        "  string trace = \"\"\n"
        "  trigger current = null\n"
        "endglobals\n"
        "function First takes nothing returns nothing\n"
        "  set trace = trace + \"A\"\n"
        "  call TriggerSleepAction(0.2)\n"
        "  set trace = trace + \"a\"\n"
        "endfunction\n"
        "function Second takes nothing returns nothing\n"
        "  call BJassAssert(GetTriggeringTrigger() == current, \"next action keeps its trigger context\")\n"
        "  set trace = trace + \"B\"\n"
        "endfunction\n"
        "function VerifySuspended takes nothing returns nothing\n"
        "  call BJassAssert(trace == \"AC\", \"caller resumed, second action still queued\")\n"
        "endfunction\n"
        "function VerifyFinished takes nothing returns nothing\n"
        "  call BJassAssert(trace == \"ACaB\", \"first action finishes before the second runs once\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set current = CreateTrigger()\n"
        "  call TriggerAddAction(current, function First)\n"
        "  call TriggerAddAction(current, function Second)\n"
        "  call TriggerExecuteWait(current)\n"
        "  call BJassAssert(trace == \"A\", \"wait call starts only the first action inline\")\n"
        "  call BJassAssert(GetTriggerEvalCount(current) == 1 and GetTriggerExecCount(current) == 1, \"wait counts once\")\n"
        "  set trace = trace + \"C\"\n"
        "endfunction\n");
    T_ASSERT(loaded);
    if (!loaded) return;
    bool const saved = WriteGame(path);
    T_ASSERT(saved);
    if (saved) {
        pump_trigger_action_frames(3);
        if (!jass_rterror_pending(level.vm)) jass_callbyname(level.vm, "VerifyFinished", false);
        T_ASSERT(!jass_rterror_pending(level.vm));
        bool const restored = ReadGame(path);
        T_ASSERT(restored);
        if (restored) {
            jass_callbyname(level.vm, "VerifySuspended", false);
            T_ASSERT(!jass_rterror_pending(level.vm));
            pump_trigger_action_frames(3);
            if (!jass_rterror_pending(level.vm)) jass_callbyname(level.vm, "VerifyFinished", false);
            T_ASSERT(!jass_rterror_pending(level.vm));
        }
    }
    remove(path);
}

TEST(wc3_jass_trigger_execute_natives, event_counts_evaluation_even_when_conditions_reject_the_event) {
    T_ASSERT(run_test_jass(
        "globals\n"
        "  trigger rejected = null\n"
        "  trigger accepted = null\n"
        "  trigger disabled = null\n"
        "  integer actions = 0\n"
        "endglobals\n"
        "function No takes nothing returns boolean\n"
        "  return false\n"
        "endfunction\n"
        "function Act takes nothing returns nothing\n"
        "  set actions = actions + 1\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local timer once = CreateTimer()\n"
        "  set rejected = CreateTrigger()\n"
        "  set accepted = CreateTrigger()\n"
        "  set disabled = CreateTrigger()\n"
        "  call TriggerAddCondition(rejected, Condition(function No))\n"
        "  call TriggerAddAction(rejected, function Act)\n"
        "  call TriggerAddAction(accepted, function Act)\n"
        "  call TriggerAddAction(disabled, function Act)\n"
        "  call DisableTrigger(disabled)\n"
        "  call TriggerRegisterTimerExpireEvent(rejected, once)\n"
        "  call TriggerRegisterTimerExpireEvent(accepted, once)\n"
        "  call TriggerRegisterTimerExpireEvent(disabled, once)\n"
        "  call TimerStart(once, 0.1, false, null)\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(actions == 1, \"only the accepted event runs its action\")\n"
        "  call BJassAssert(GetTriggerEvalCount(rejected) == 1 and GetTriggerExecCount(rejected) == 0, \"rejected event counts only evaluation\")\n"
        "  call BJassAssert(GetTriggerEvalCount(accepted) == 1 and GetTriggerExecCount(accepted) == 1, \"accepted event counts both\")\n"
        "  call BJassAssert(GetTriggerEvalCount(disabled) == 0 and GetTriggerExecCount(disabled) == 0, \"disabled event counts neither\")\n"
        "endfunction\n"));
    level.time += FRAMETIME;
    G_RunTimers();
    jass_runevents(level.vm);
    jass_callbyname(level.vm, "Verify", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}
#endif
