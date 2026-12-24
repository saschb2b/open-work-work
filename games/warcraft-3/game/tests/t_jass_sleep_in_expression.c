#ifdef BZ_TESTS

/* A script function that sleeps while an expression waits for its value (#3393). 1.29.2 goes on after the sleep in every
 * kind of statement (tools/parity/probes/sleep-in-expression.j), and AMAI builds, trains and expands through such calls.
 * Only `call f()` and `if f()` did so here: anywhere else the rest of the function, and of its callers, never ran. */
#include "t_jass_memory.h"
#include "../../jass/jstate.h"

#define SX_FRAMES 12u // frames; more than the waits of any case below take

/* Each function writes what it does to `log`: "w1" as it goes to sleep with 1, "k1" as it wakes. */
static char const sx_prelude[] =
    "globals\n"
    "  string log = \"\"\n"
    "  integer array slot\n"
    "endglobals\n"
    "function Note takes string s returns nothing\n"
    "  set log = log + s + \" \"\n"
    "endfunction\n"
    "function Wait takes integer v returns integer\n"
    "  call Note(\"w\" + I2S(v))\n"
    "  call TriggerSleepAction(0.1)\n"
    "  call Note(\"k\" + I2S(v))\n"
    "  return v\n"
    "endfunction\n"
    "function Is takes integer v returns boolean\n"
    "  return Wait(v) == v\n"
    "endfunction\n";

static void sx_play(cstring_t functions, cstring_t body, cstring_t want, bool reload) {
    static char source[8192];
    snprintf(source, sizeof(source),
        "%s%sfunction main takes nothing returns nothing\n  local integer x = 0\n%s\nendfunction\n"
        "function Check takes nothing returns nothing\n  call BJassAssert(log == \"%s\", log)\nendfunction\n",
        sx_prelude, functions, body, want);
    reset_entities();
    level.time = 1000;
    T_ASSERT(run_test_jass(source));
    FOR_LOOP(i, SX_FRAMES) {
        if (reload) T_ASSERT(jass_memory_reload());
        level.time += FRAMETIME;
        jass_runevents(level.vm);
    }
    jass_callbyname(level.vm, "Check", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "sleep in expression: %s\n", jass_rterror_message(level.vm));
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* Straight through, and again with a save and a load before every frame. */
#define SX_TEST(NAME, FUNCTIONS, BODY, WANT) \
    TEST(wc3_jass_sleep_in_expression, NAME) { sx_play(FUNCTIONS, BODY, WANT, false); } \
    TEST(wc3_jass_sleep_in_expression, NAME##_after_a_load) { sx_play(FUNCTIONS, BODY, WANT, true); }

SX_TEST(a_set_goes_on, "", "set x = Wait(1)\ncall Note(I2S(x))", "w1 k1 1 ")

SX_TEST(a_local_goes_on,
    "function Local takes nothing returns nothing\n"
    "  local integer y = Wait(2)\n"
    "  call Note(I2S(y))\n"
    "endfunction\n",
    "call Local()", "w2 k2 2 ")

SX_TEST(a_return_goes_on,
    "function Pass takes integer v returns integer\n"
    "  return Wait(v)\n"
    "endfunction\n",
    "set x = Pass(3)\ncall Note(I2S(x))", "w3 k3 3 ")

/* What stands to the left was read before the sleep and is kept. */
SX_TEST(a_sum_keeps_its_left_side,
    "function Change takes nothing returns integer\n"
    "  set slot[1] = 7\n"
    "  return Wait(4)\n"
    "endfunction\n",
    "set slot[1] = 10\nset x = slot[1] + Change() * 2\ncall Note(I2S(x))", "w4 k4 18 ")

SX_TEST(a_text_keeps_its_left_side, "", "call Note(\"a\" + I2S(Wait(5)) + \"b\")", "w5 k5 a5b ")

SX_TEST(an_element_is_set, "",
    "set slot[Wait(5)] = Wait(6)\ncall Note(I2S(slot[5]))", "w5 k5 w6 k6 6 ")

SX_TEST(an_element_is_read, "",
    "set slot[20] = 21\nset x = slot[Wait(20)]\ncall Note(I2S(x))", "w20 k20 21 ")

SX_TEST(a_condition_is_answered, "",
    "if Wait(7) == 7 then\ncall Note(\"yes\")\nelse\ncall Note(\"no\")\nendif", "w7 k7 yes ")

SX_TEST(an_elseif_is_answered, "",
    "if x == 1 then\ncall Note(\"one\")\nelseif Wait(13) == 13 then\ncall Note(\"yes\")\nelse\ncall Note(\"no\")\nendif",
    "w13 k13 yes ")

/* The right side of `and` and `or` runs only when the left one leaves the answer open, before and after a sleep. */
SX_TEST(a_logic_term_is_answered, "",
    "if x == 0 and Is(8) and not Is(9) then\ncall Note(\"no\")\nendif\n"
    "if x == 1 and Is(10) then\ncall Note(\"no\")\nendif\n"
    "if Is(11) or Is(12) then\ncall Note(\"yes\")\nendif", "w8 k8 w9 k9 w11 k11 yes ")

SX_TEST(a_loop_ends, "",
    "loop\nset x = x + 1\nexitwhen Is(x) and x == 2\nendloop\ncall Note(I2S(x))", "w1 k1 w2 k2 2 ")

SX_TEST(a_call_gets_its_arguments,
    "function Two takes integer a, string s, integer b returns nothing\n"
    "  call Note(I2S(a) + s + I2S(b))\n"
    "endfunction\n",
    "call Two(Wait(10), \"and\", Wait(11))", "w10 k10 w11 k11 10and11 ")

SX_TEST(a_condition_gets_its_arguments,
    "function Same takes integer a, integer b returns boolean\n"
    "  return Wait(a) == b\n"
    "endfunction\n",
    "if not Same(Wait(1), Wait(2)) then\ncall Note(\"differ\")\nendif", "w1 k1 w2 k2 w1 k1 differ ")

/* A function goes on in the middle of a loop and of a branch with its own locals. */
SX_TEST(a_function_goes_on_where_it_slept,
    "function Sum takes integer rounds returns integer\n"
    "  local integer i = 0\n"
    "  local integer sum = 0\n"
    "  loop\n"
    "    exitwhen i == rounds\n"
    "    set i = i + 1\n"
    "    if i == 2 and Is(i) then\n"
    "      set sum = sum + 100\n"
    "      call TriggerSleepAction(0.0)\n"
    "    elseif i == 3 then\n"
    "      set sum = sum + Wait(i)\n"
    "    endif\n"
    "    set sum = sum + 1\n"
    "  endloop\n"
    "  return sum\n"
    "endfunction\n",
    "set x = 1000 + Sum(3)\ncall Note(I2S(x))", "w2 k2 w3 k3 1106 ")

SX_TEST(a_function_as_the_whole_condition_goes_on, "",
    "if not Is(1) then\ncall Note(\"no\")\nelseif Is(2) then\ncall Note(\"yes\")\nendif", "w1 k1 w2 k2 yes ")

/* Handles, reals and booleans wait on the stack as well. */
SX_TEST(other_values_wait_too,
    "globals\n"
    "  timer clock = null\n"
    "endglobals\n"
    "function Keep takes timer t, real r, boolean b, unit none, integer v, code c returns nothing\n"
    "  if t == clock and r == 0.5 and b and none == null and v == 1 then\n"
    "    call Note(\"kept\")\n"
    "  endif\n"
    "endfunction\n"
    "function Nothing takes nothing returns nothing\n"
    "endfunction\n",
    "set clock = CreateTimer()\ncall Keep(clock, 0.5, x == 0, null, Wait(1), function Nothing)", "w1 k1 kept ")

/* An index of each player's own waits like any other, before the element is read and before it is set. It was read again
 * in each player's context, where a sleep ended it with nothing, so every player got element 0. */
SX_TEST(an_index_per_player_waits,
    "function Mine takes nothing returns integer\n"
    "  call TriggerSleepAction(0.1)\n"
    "  return GetPlayerId(GetLocalPlayer())\n"
    "endfunction\n",
    "set slot[0] = 5\nset slot[1] = 6\nset slot[Mine()] = slot[Mine()] + 10\nset x = GetPlayerId(GetLocalPlayer())\n"
    "if x == 0 and slot[0] == 15 and slot[1] == 6 then\nset x = -1\nendif\n"
    "if x == 1 and slot[0] == 5 and slot[1] == 16 then\nset x = -1\nendif\n"
    "if x > 1 and slot[0] == 5 and slot[1] == 6 and slot[x] == 10 then\nset x = -1\nendif\ncall Note(I2S(x))", "-1 ")

/* The actions of one trigger run one after the other, however deep the first of them sleeps. */
SX_TEST(actions_wait_for_each_other,
    "function First takes nothing returns nothing\n"
    "  call Note(\"a\" + I2S(Wait(1)))\n"
    "endfunction\n"
    "function Empty takes nothing returns nothing\n"
    "endfunction\n"
    "function Last takes nothing returns nothing\n"
    "  call Note(\"b\")\n"
    "  call TriggerSleepAction(0.1)\n"
    "  call Note(\"c\")\n"
    "endfunction\n",
    "local trigger t = CreateTrigger()\ncall TriggerAddAction(t, function First)\n"
    "call TriggerAddAction(t, function Empty)\ncall TriggerAddAction(t, function Last)\n"
    "call TriggerExecuteWait(t)\ncall Note(\"main\")", "w1 main k1 a1 b c ")

/* World Editor's `debug` lines never run, in a function that an expression calls either. They ran there. */
SX_TEST(a_debug_line_is_skipped,
    "function Quiet takes integer v returns integer\n"
    "  debug call Note(\"debug\")\n"
    "  debug set v = 0\n"
    "  return Wait(v)\n"
    "endfunction\n",
    "debug call Note(\"debug\")\nset x = Quiet(1)\ncall Note(I2S(x))", "w1 k1 1 ")

/* A callback of a native ends at its sleep, and the thread that called the native goes on at once: 1.29.2 wrote
 * "14 ends" in the moment of "14 waits" and never woke. The caller slept in its place here. */
static void sx_callback(cstring_t functions, cstring_t body, cstring_t want) {
    sx_play(functions, body, want, false);
    T_EQ(level.vm->coroutines == NULL, true);
}

TEST(wc3_jass_sleep_in_expression, a_callback_ends_at_its_sleep) {
    sx_callback(
        "function Callback takes nothing returns nothing\n"
        "  if Is(14) then\n"
        "    call Note(\"never\")\n"
        "  endif\n"
        "  call Note(\"never\")\n"
        "endfunction\n",
        "local force f = CreateForce()\ncall ForceAddPlayer(f, Player(0))\ncall ForceAddPlayer(f, Player(1))\n"
        "call ForForce(f, function Callback)\ncall Note(\"end\")\ncall Note(I2S(Wait(1)))", "w14 w14 end w1 k1 1 ");
}

TEST(wc3_jass_sleep_in_expression, a_condition_that_sleeps_is_false) {
    sx_callback(
        "function Condition15 takes nothing returns boolean\n"
        "  return Is(15)\n"
        "endfunction\n",
        "local trigger t = CreateTrigger()\n"
        "call TriggerAddCondition(t, Condition(function Condition15))\n"
        "if TriggerEvaluate(t) then\ncall Note(\"yes\")\nendif\ncall Note(\"end\")", "w15 end ");
}

/* An error after the sleep ends the thread like any other. */
TEST(wc3_jass_sleep_in_expression, an_error_after_the_sleep_ends_the_thread) {
    reset_entities();
    level.time = 1000;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer count = 0\n"
        "endglobals\n"
        "function Bad takes nothing returns integer\n"
        "  local integer x\n"
        "  call TriggerSleepAction(0.1)\n"
        "  set count = count + 1\n"
        "  return x\n"
        "endfunction\n"
        "function Check takes nothing returns nothing\n"
        "  call BJassAssert(count == 1, I2S(count))\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set count = 5 + Bad()\n"
        "  set count = 9\n"
        "endfunction\n"));
    FOR_LOOP(i, 3) {
        level.time += FRAMETIME;
        jass_runevents(level.vm);
    }
    T_ASSERT(jass_rterror_pending(level.vm));
    jass_rterror_clear(level.vm);
    jass_callbyname(level.vm, "Check", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* A thread asleep three calls deep, with a value kept on the stack at each. */
static void sx_deep_thread(void) {
    reset_entities();
    level.time = 1000;
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer count = 0\n"
        "endglobals\n"
        "function Inner takes integer v returns integer\n"
        "  loop\n"
        "    exitwhen v == 0\n"
        "    if v > 1 or count == 0 then\n"
        "      call TriggerSleepAction(0.1)\n"
        "    endif\n"
        "    set v = v - 1\n"
        "  endloop\n"
        "  return 3\n"
        "endfunction\n"
        "function Outer takes integer v returns integer\n"
        "  return v * Inner(v)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set count = 5 + Outer(2)\n"
        "endfunction\n"));
}

/* The debug logs' chain of callers goes through the expressions that wait. */
TEST(wc3_jass_sleep_in_expression, the_call_chain_names_the_callers) {
    char chain[32];
    sx_deep_thread();
    level.vm->current_coroutine = level.vm->coroutines;
    level.vm->calling_function = jass_functionbyname(level.vm, "Inner");
    T_EQ(jass_formatcallchain(level.vm, chain, sizeof(chain)), 22u);
    T_STREQ(chain, "Inner <- Outer <- main");
    T_EQ(jass_formatcallchain(level.vm, chain, 10), 9u);
    T_STREQ(chain, "Inner <- ");
    level.vm->current_coroutine = NULL;
    level.vm->calling_function = NULL;
}

/* A save with any one byte of the thread damaged is refused, or plays on in some way, and never crashes. */
TEST(wc3_jass_sleep_in_expression, a_damaged_thread_is_refused_or_plays_on) {
    static jassMemory_t memory;
    uint32_t refused = 0;
    sx_deep_thread();
    memory.size = 0;
    T_ASSERT(jass_writesnapshot(level.vm, &(jassSnapshot_t){ &memory, jass_memory_write }));
    for (uint32_t i = memory.size - 500; i < memory.size; i++) { /* the thread is the last of a save, about that long */
        memory.bytes[i] ^= 0xFF;
        memory.at = 0;
        if (jass_readsnapshot(level.vm, &(jassSnapshot_t){ &memory, jass_memory_read })) {
            level.time += FRAMETIME;
            jass_runevents(level.vm);
            jass_rterror_clear(level.vm);
        } else refused++;
        memory.bytes[i] ^= 0xFF;
    }
    T_ASSERT(refused > 100);
    memory.at = 0;
    T_ASSERT(jass_readsnapshot(level.vm, &(jassSnapshot_t){ &memory, jass_memory_read }));
}

#endif
