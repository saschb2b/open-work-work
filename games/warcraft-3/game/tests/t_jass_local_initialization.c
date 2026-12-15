#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_jass_local_initialization, unassigned_local_read_ends_only_its_thread) {
    static cstring_t const types[] = { "integer", "real", "boolean", "string", "unit" };
    FOR_LOOP(i, sizeof(types) / sizeof(types[0])) {
        char script[1300];
        snprintf(script, sizeof(script),
            "globals\n"
            "  integer stage = 0\n"
            "endglobals\n"
            "function ReadUnassigned takes nothing returns %s\n"
            "  local %s value\n"
            "  return value\n"
            "endfunction\n"
            "function AbortChild takes nothing returns nothing\n"
            "  local %s out\n"
            "  set stage = 1\n"
            "  set out = ReadUnassigned()\n"
            "  set stage = 2\n"
            "endfunction\n"
            "function Sibling takes nothing returns nothing\n"
            "  set stage = 3\n"
            "endfunction\n"
            "function main takes nothing returns nothing\n"
            "  call ExecuteFunc(\"AbortChild\")\n"
            "  call BJassAssert(stage == 1, \"only the reading child stopped\")\n"
            "  call ExecuteFunc(\"Sibling\")\n"
            "  call BJassAssert(stage == 3, \"sibling still ran\")\n"
            "  call QuestSetCompleted(CreateQuest(), true)\n"
            "endfunction\n", types[i], types[i], types[i]);
        T_ASSERT(run_test_jass_error(script, "read of an uninitialized local"));
        T_ASSERT(level.quests[0].completed);
        G_RemoveQuest(&level.quests[0]);
    }
}

TEST(wc3_jass_local_initialization, initialized_locals_and_default_global_values_still_read) {
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer globalNumber\n"
        "  boolean globalFlag\n"
        "  unit globalUnit\n"
        "  integer array numbers\n"
        "  unit array units\n"
        "endglobals\n"
        "function CheckParameter takes unit u returns nothing\n"
        "  call BJassAssert(u == null, \"null argument initializes parameter\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local integer zero = 0\n"
        "  local real fraction = 0.0\n"
        "  local boolean off = false\n"
        "  local unit u\n"
        "  local string s = null\n"
        "  set u = null\n"
        "  call BJassAssert(zero == 0 and fraction == 0.0 and not off, \"explicit numeric and boolean zeros\")\n"
        "  call BJassAssert(u == null and s == null, \"assignment and initializer both accept a null\")\n"
        "  call CheckParameter(null)\n"
        "  call BJassAssert(globalNumber == 0 and not globalFlag and globalUnit == null, \"globals have defaults\")\n"
        "  call BJassAssert(numbers[8192] == 0 and units[0] == null, \"missing array elements have defaults\")\n"
        "endfunction\n"));
}

TEST(wc3_jass_local_initialization, saving_suspended_locals_distinguishes_null_from_unassigned) {
    cstring_t path = Test_TempPath("wc3-jass-unassigned-locals.sav");
    bool const loaded = run_test_jass(
        "globals\n"
        "  integer stage = 0\n"
        "endglobals\n"
        "function Suspended takes nothing returns nothing\n"
        "  local unit unassigned\n"
        "  local unit assigned = null\n"
        "  local string missing = null\n"
        "  local integer zero = 0\n"
        "  local boolean off = false\n"
        "  call TriggerSleepAction(0.2)\n"
        "  call BJassAssert(assigned == null and missing == null, \"restored explicit null values\")\n"
        "  call BJassAssert(zero == 0 and not off, \"restored explicit numeric and boolean zeros\")\n"
        "  set stage = 1\n"
        "  call BJassAssert(unassigned == null, \"this read must end the thread before it compares\")\n"
        "  set stage = 2\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(stage == 1, \"initialized values read and unassigned value stopped the frame\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call ExecuteFunc(\"Suspended\")\n"
        "endfunction\n");
    T_ASSERT(loaded);
    if (!loaded) return;

    bool const saved = WriteGame(path);
    T_ASSERT(saved);
    if (saved) {
        bool const restored = ReadGame(path);
        T_ASSERT(restored);
        if (restored) {
            FOR_LOOP(i, 3) {
                level.time += FRAMETIME;
                jass_runevents(level.vm);
                if (jass_rterror_pending(level.vm)) break;
            }
            T_ASSERT(jass_rterror_pending(level.vm));
            T_STREQ(jass_rterror_message(level.vm), "read of an uninitialized local");
            jass_rterror_clear(level.vm);
            jass_callbyname(level.vm, "Verify", false);
            T_ASSERT(!jass_rterror_pending(level.vm));
        }
    }
    remove(path);
}
#endif
