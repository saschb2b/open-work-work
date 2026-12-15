#ifdef BZ_TESTS
#include "t_utils.h"

#define TRIGGER_CALLBACKS \
    "globals\n" \
    "  string trace = \"\"\n" \
    "  boolean middlePasses = false\n" \
    "  trigger watched = null\n" \
    "endglobals\n" \
    "function CondA takes nothing returns boolean\n" \
    "  set trace = trace + \"A\"\n" \
    "  return true\n" \
    "endfunction\n" \
    "function CondB takes nothing returns boolean\n" \
    "  set trace = trace + \"B\"\n" \
    "  return middlePasses\n" \
    "endfunction\n" \
    "function CondC takes nothing returns boolean\n" \
    "  set trace = trace + \"C\"\n" \
    "  return true\n" \
    "endfunction\n" \
    "function ActX takes nothing returns nothing\n" \
    "  set trace = trace + \"x\"\n" \
    "endfunction\n" \
    "function ActY takes nothing returns nothing\n" \
    "  set trace = trace + \"y\"\n" \
    "endfunction\n" \
    "function ActZ takes nothing returns nothing\n" \
    "  set trace = trace + \"z\"\n" \
    "endfunction\n" \
    "function AddCallbacks takes trigger t returns nothing\n" \
    "  call TriggerAddCondition(t, Condition(function CondA))\n" \
    "  call TriggerAddCondition(t, Condition(function CondB))\n" \
    "  call TriggerAddCondition(t, Condition(function CondC))\n" \
    "  call TriggerAddAction(t, function ActX)\n" \
    "  call TriggerAddAction(t, function ActY)\n" \
    "  call TriggerAddAction(t, function ActZ)\n" \
    "endfunction\n"

TEST(wc3_jass_trigger_callback_order, direct_evaluation_checks_every_condition_in_order) {
    T_ASSERT(run_test_jass(TRIGGER_CALLBACKS
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call AddCallbacks(t)\n"
        "  call BJassAssert(not TriggerEvaluate(t), \"one false condition makes the trigger false\")\n"
        "  call BJassAssert(trace == \"ABC\", \"conditions run in order even after false\")\n"
        "  call TriggerClearConditions(t)\n"
        "  call BJassAssert(TriggerEvaluate(t), \"an empty condition list passes\")\n"
        "  set trace = \"\"\n"
        "  call TriggerAddCondition(t, Condition(function CondB))\n"
        "  call TriggerAddCondition(t, Condition(function CondC))\n"
        "  call BJassAssert(not TriggerEvaluate(t) and trace == \"BC\", \"a first false still runs the next condition\")\n"
        "endfunction\n"));
}

TEST(wc3_jass_trigger_callback_order, direct_execution_and_callback_handles) {
    T_ASSERT(run_test_jass(TRIGGER_CALLBACKS
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  local triggeraction secondAction\n"
        "  local triggercondition secondCondition\n"
        "  call TriggerAddAction(t, function ActX)\n"
        "  set secondAction = TriggerAddAction(t, function ActY)\n"
        "  call TriggerAddAction(t, function ActZ)\n"
        "  call TriggerExecute(t)\n"
        "  call BJassAssert(trace == \"xyz\", \"direct actions run in order\")\n"
        "  set trace = \"\"\n"
        "  call TriggerRemoveAction(t, secondAction)\n"
        "  call TriggerAddAction(t, function ActY)\n"
        "  call TriggerExecute(t)\n"
        "  call BJassAssert(trace == \"xzy\", \"remove by handle and append again\")\n"
        "  call TriggerClearActions(t)\n"
        "  call TriggerAddAction(t, function ActX)\n"
        "  set trace = \"\"\n"
        "  call TriggerExecute(t)\n"
        "  call BJassAssert(trace == \"x\", \"cleared action list is reusable\")\n"
        "  call TriggerAddCondition(t, Condition(function CondA))\n"
        "  set secondCondition = TriggerAddCondition(t, Condition(function CondB))\n"
        "  call TriggerAddCondition(t, Condition(function CondC))\n"
        "  call TriggerRemoveCondition(t, secondCondition)\n"
        "  set trace = \"\"\n"
        "  call BJassAssert(TriggerEvaluate(t) and trace == \"AC\", \"condition handle removes only its callback\")\n"
        "endfunction\n"));
}

TEST(wc3_jass_trigger_callback_order, boolexpr_nodes_still_short_circuit) {
    T_ASSERT(run_test_jass(TRIGGER_CALLBACKS
        "function main takes nothing returns nothing\n"
        "  local trigger t = CreateTrigger()\n"
        "  call TriggerAddCondition(t, And(Condition(function CondB), Condition(function CondC)))\n"
        "  call BJassAssert(not TriggerEvaluate(t) and trace == \"B\", \"And skips its right operand\")\n"
        "  call TriggerClearConditions(t)\n"
        "  set trace = \"\"\n"
        "  call TriggerAddCondition(t, Or(Condition(function CondA), Condition(function CondB)))\n"
        "  call BJassAssert(TriggerEvaluate(t) and trace == \"A\", \"Or skips its right operand\")\n"
        "endfunction\n"));
}

TEST(wc3_jass_trigger_callback_order, event_checks_all_conditions_and_runs_actions_only_if_they_pass) {
    bool const loaded = run_test_jass(TRIGGER_CALLBACKS
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(1), 'hpea', 0.0, 0.0, 0.0)\n"
        "  set watched = CreateTrigger()\n"
        "  call TriggerRegisterUnitEvent(watched, u, EVENT_UNIT_DEATH)\n"
        "  call AddCallbacks(watched)\n"
        "endfunction\n"
        "function VerifyFalse takes nothing returns nothing\n"
        "  call BJassAssert(trace == \"ABC\", \"event checks all conditions but runs no action on false\")\n"
        "endfunction\n"
        "function Allow takes nothing returns nothing\n"
        "  set trace = \"\"\n"
        "  set middlePasses = true\n"
        "endfunction\n"
        "function VerifyTrue takes nothing returns nothing\n"
        "  call BJassAssert(trace == \"ABCxyz\", \"event conditions and actions each run in registration order\")\n"
        "endfunction\n");
    T_ASSERT(loaded);
    if (!loaded) return;

    edict_t *unit = NULL;
    FILTER_EDICTS(ent, ent->inuse && ent->s.player == 1 && ent->class_id == MAKEFOURCC('h','p','e','a')) unit = ent;
    T_NOT_NULL(unit);
    if (!unit) return;

    G_PublishEvent(unit, EVENT_UNIT_DEATH);
    G_RunEvents();
    jass_runevents(level.vm);
    jass_callbyname(level.vm, "VerifyFalse", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    jass_rterror_clear(level.vm);

    jass_callbyname(level.vm, "Allow", false);
    G_PublishEvent(unit, EVENT_UNIT_DEATH);
    G_RunEvents();
    jass_runevents(level.vm);
    jass_callbyname(level.vm, "VerifyTrue", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_jass_trigger_callback_order, callback_order_survives_reload) {
    cstring_t path = Test_TempPath("wc3-trigger-callback-order.sav");
    bool const loaded = run_test_jass(TRIGGER_CALLBACKS
        "function main takes nothing returns nothing\n"
        "  set watched = CreateTrigger()\n"
        "  call AddCallbacks(watched)\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call TriggerAddAction(watched, function ActX)\n"
        "  call BJassAssert(not TriggerEvaluate(watched), \"restored false condition still counts\")\n"
        "  call TriggerExecute(watched)\n"
        "  call BJassAssert(trace == \"ABCxyzx\", \"restored callbacks keep their order and accept an append\")\n"
        "endfunction\n");
    T_ASSERT(loaded);
    if (!loaded) return;

    bool const saved = WriteGame(path);
    T_ASSERT(saved);
    if (saved) {
        bool const restored = ReadGame(path);
        T_ASSERT(restored);
        if (restored) {
            jass_callbyname(level.vm, "Verify", false);
            T_ASSERT(!jass_rterror_pending(level.vm));
        }
    }
    remove(path);
}
#endif
