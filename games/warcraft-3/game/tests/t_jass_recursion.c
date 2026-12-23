#ifdef BZ_TESTS
#include "t_utils.h"
#include "../g_local.h"
#include "../g_save.h"
#include "../../jass/jstate.h"

#define RECURSION_PROBE(PRE, DEPTH, POST) \
    "globals\n" \
    "  integer probe_depth = -1\n" \
    "  integer probe_result = -1\n" \
    "endglobals\n" \
    "function Probe_Recurse takes integer n returns integer\n" \
    "  set probe_depth = n\n" \
    "  if n <= 0 then\n" \
    "    return 0\n" \
    "  endif\n" \
    "  return 1 + Probe_Recurse(n - 1)\n" \
    "endfunction\n" \
    "function Probe_I takes string label, integer value returns nothing\n" \
    "  set probe_result = value\n" \
    "endfunction\n" \
    "function Probe_Rec takes nothing returns nothing\n" \
        PRE \
    "  call Probe_I(\"rec" DEPTH "\", Probe_Recurse(" DEPTH "))\n" \
    "  call BJassAssert(probe_result == " DEPTH " and probe_depth == 0, \"completed recursion\")\n" \
        POST \
    "endfunction\n" \
    "function main takes nothing returns nothing\n" \
    "  call ExecuteFunc(\"Probe_Rec\")\n" \
    "endfunction\n"

TEST(wc3_jass_recursion, pure2_non_tail_depth_60) {
    T_ASSERT(run_test_jass(RECURSION_PROBE("", "60", "")));
}

TEST(wc3_jass_recursion, pure2_non_tail_depth_64) {
    T_ASSERT(run_test_jass(RECURSION_PROBE("", "64", "")));
}

TEST(wc3_jass_recursion, pure2_non_tail_depth_5000) {
    T_ASSERT(run_test_jass(RECURSION_PROBE("", "5000", "")));
}

TEST(wc3_jass_recursion, pure2_non_tail_depth_20000) {
    T_ASSERT(run_test_jass(RECURSION_PROBE("", "20000",
        "  call BJassAssert(Probe_Recurse(60) == 60, \"a later call starts with an empty frame\")\n")));
}

TEST(wc3_jass_recursion, locals_and_arguments_survive_growth_and_short_circuit) {
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer order = 0\n"
        "endglobals\n"
        "function Mark takes integer digit returns integer\n"
        "  set order = 10 * order + digit\n"
        "  return digit\n"
        "endfunction\n"
        "function Sum takes integer n returns integer\n"
        "  local integer term = n\n"
        "  if n == 0 then\n"
        "    call Mark(2)\n"
        "    return 0\n"
        "  endif\n"
        "  return Sum(n - 1) + term\n"
        "endfunction\n"
        "function Check takes integer first, integer middle, integer last returns nothing\n"
        "  call BJassAssert(first == 1 and middle == 12502500 and last == 3, \"arguments and recursive sum\")\n"
        "  call BJassAssert(order == 123, \"left to right argument order\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call Check(Mark(1), Sum(5000), Mark(3))\n"
        "  call BJassAssert(true or Sum(5000) == 0, \"short-circuit OR\")\n"
        "  if false and Sum(5000) == 0 then\n"
        "    call BJassAssert(false, \"short-circuit AND\")\n"
        "  endif\n"
        "  call BJassAssert(order == 123, \"skipped recursion had no effects\")\n"
        "endfunction\n"));
}

TEST(wc3_jass_recursion, synchronous_callback_error_releases_frames_and_slots) {
    T_ASSERT(run_test_jass(
        "globals\n"
        "  trigger inner = null\n"
        "  boolean continued = false\n"
        "endglobals\n"
        "function Recurse takes integer n returns integer\n"
        "  if n == 0 then\n"
        "    call BJassAssert(false, \"recursive base failure\")\n"
        "    return 0\n"
        "  endif\n"
        "  return 1 + Recurse(n - 1)\n"
        "endfunction\n"
        "function Check takes nothing returns boolean\n"
        "  return Recurse(5000) > 0\n"
        "endfunction\n"
        "function Evaluate takes nothing returns nothing\n"
        "  call TriggerEvaluate(inner)\n"
        "  set continued = true\n"
        "endfunction\n"
        "function Independent takes nothing returns nothing\n"
        "  call BJassAssert(not continued, \"the failed call stopped before assigning\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set inner = CreateTrigger()\n"
        "  call TriggerAddCondition(inner, Condition(function Check))\n"
        "endfunction\n"));
    jass_callbyname(level.vm, "Evaluate", false);
    T_ASSERT(jass_rterror_pending(level.vm));
    T_STREQ(jass_rterror_message(level.vm), "assertion failed: recursive base failure");
    T_EQ(level.vm->num_stack, 0u);
    T_EQ(level.vm->eval_depth, 0u);
    T_EQ(level.vm->native_depth, 0u);
    T_EQ(level.vm->stack_pages_used, 1u);
    T_NULL(level.vm->eval_page);
    jass_rterror_clear(level.vm);
    jass_callbyname(level.vm, "Independent", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_jass_recursion, synchronous_recursion_preserves_player_lanes) {
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer array values\n"
        "endglobals\n"
        "function ReadLane takes integer n returns integer\n"
        "  if n == 0 then\n"
        "    return values[GetPlayerId(GetLocalPlayer())]\n"
        "  endif\n"
        "  return 1 + ReadLane(n - 1)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local integer result = 0\n"
        "  set values[1] = 9\n"
        "  set result = ReadLane(60)\n"
        "  if GetLocalPlayer() == Player(1) then\n"
        "    call BJassAssert(result == 69, \"player one's value\")\n"
        "  else\n"
        "    call BJassAssert(result == 60, \"other players' default\")\n"
        "  endif\n"
        "endfunction\n"));
}

TEST(wc3_jass_recursion, suspended_frame_reloads_after_deep_evaluation) {
    cstring_t const path = Test_TempPath("wc3-jass-recursion.sav");
    bool const loaded = run_test_jass(RECURSION_PROBE("", "5000",
        "  call TriggerSleepAction(0.2)\n"
        "  call BJassAssert(Probe_Recurse(64) == 64, \"a restored frame can recurse\")\n"
        "  set probe_result = 64\n")
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(probe_result == 64, \"the restored frame resumed after sleeping\")\n"
        "endfunction\n");
    T_ASSERT(loaded);
    if (!loaded) return;
    jasscoroutine_t const *co = level.vm->coroutines;
    T_NOT_NULL(co);
    if (!co) return;
    T_EQ(co->state->num_stack, 1u);
    T_EQ(co->state->stack_pages_used, 1u);
    T_EQ(co->state->eval_depth, 2u); /* its function and the statements left of it */
    bool const saved = WriteGame(path);
    T_ASSERT(saved);
    if (saved) {
        bool const restored = ReadGame(path);
        T_ASSERT(restored);
        if (restored) {
            FOR_LOOP(i, 3) {
                level.time += FRAMETIME;
                jass_runevents(level.vm);
            }
            T_ASSERT(!jass_rterror_pending(level.vm));
            jass_callbyname(level.vm, "Verify", false);
            T_ASSERT(!jass_rterror_pending(level.vm));
        }
    }
    remove(path);
}

#undef RECURSION_PROBE
#endif
