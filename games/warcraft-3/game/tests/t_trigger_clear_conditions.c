#ifdef BZ_TESTS
#include "t_utils.h"

/* A stale head must stop the test before any dispatch or fixture cleanup can walk the freed list. */
static bool clear_conditions_check_empty(trigger_t *trigger) {
    bool const empty = trigger->conditions == NULL;
    T_ASSERT(trigger->conditions == NULL);
    if (!empty)
        trigger->conditions = NULL;
    return empty;
}

TEST(wc3_trigger_clear_conditions, cleared_trigger_can_evaluate_and_accept_new_conditions) {
    uint32_t const slot = level.num_triggers;
    bool const loaded = run_test_jass(
        "globals\n"
        "  trigger tested = null\n"
        "  integer actionsRun = 0\n"
        "endglobals\n"
        "function Reject takes nothing returns boolean\n"
        "  return false\n"
        "endfunction\n"
        "function CountAction takes nothing returns nothing\n"
        "  set actionsRun = actionsRun + 1\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  set tested = CreateTrigger()\n"
        "  call TriggerAddAction(tested, function CountAction)\n"
        "  call TriggerAddCondition(tested, Condition(function Reject))\n"
        "  call TriggerAddCondition(tested, Condition(function Reject))\n"
        "  call BJassAssert(not TriggerEvaluate(tested), \"installed condition rejects\")\n"
        "  call TriggerClearConditions(tested)\n"
        "endfunction\n"
        "function Reuse takes nothing returns nothing\n"
        "  call BJassAssert(TriggerEvaluate(tested), \"cleared trigger accepts\")\n"
        "  call TriggerExecute(tested)\n"
        "  call BJassAssert(actionsRun == 1, \"clearing conditions keeps the action\")\n"
        "  call TriggerAddCondition(tested, Condition(function Reject))\n"
        "  call BJassAssert(not TriggerEvaluate(tested), \"replacement condition rejects\")\n"
        "  call TriggerClearConditions(tested)\n"
        "endfunction\n"
        "function ClearAndDestroy takes nothing returns nothing\n"
        "  call TriggerClearConditions(tested)\n"
        "  call BJassAssert(TriggerEvaluate(tested), \"clearing an empty trigger still accepts\")\n"
        "  call DestroyTrigger(tested)\n"
        "endfunction\n");
    T_ASSERT(loaded);
    T_EQ(level.num_triggers, slot + 1);
    if (!loaded || level.num_triggers != slot + 1)
        return;
    trigger_t *trigger = &level.triggers[slot];
    if (!clear_conditions_check_empty(trigger))
        return;

    jass_callbyname(level.vm, "Reuse", true);
    jass_runevents(level.vm);
    bool const reused = !jass_rterror_pending(level.vm);
    T_ASSERT(reused);
    if (!reused || !clear_conditions_check_empty(trigger))
        return;

    jass_callbyname(level.vm, "ClearAndDestroy", true);
    jass_runevents(level.vm);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_ASSERT(trigger->destroyed);
    clear_conditions_check_empty(trigger);
}
#endif
