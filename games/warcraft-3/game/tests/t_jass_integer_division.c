#ifdef BZ_TESTS
#include "t_utils.h"

/* A failed divide stops the child before its next statement. Its caller and another child still finish. */
TEST(wc3_jass_integer_division, invalid_quotients_end_only_the_current_thread) {
    static struct {
        cstring_t expression;
        cstring_t error;
    } const cases[] = {
        { "5 / zero", "integer division by zero" },
        { "5 / 0", "integer division by zero" },
        { "5 - (5 / zero) * zero", "integer division by zero" },
        { "(-2147483647 - 1) / (-1)", "integer division overflow" },
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        char script[1300];
        snprintf(script, sizeof(script),
            "native ExecuteFunc takes string name returns nothing\n"
            "globals\n"
            "  integer attempts = 0\n"
            "endglobals\n"
            "function Divide takes integer zero returns integer\n"
            "  return %s\n"
            "endfunction\n"
            "function FailingThread takes nothing returns nothing\n"
            "  local integer result = 0\n"
            "  set attempts = 1\n"
            "  set result = Divide(0)\n"
            "  set attempts = 2\n"
            "endfunction\n"
            "function OtherThread takes nothing returns nothing\n"
            "  call BJassAssert((-5) / 2 == -2, \"integer division truncates toward zero\")\n"
            "  call BJassAssert(5.0 / 2.0 == 2.5, \"real division keeps fractions\")\n"
            "  call BJassAssert(5 / 2.0 == 2.5 and 5.0 / 2 == 2.5, \"mixed division keeps fractions\")\n"
            "  set attempts = 3\n"
            "endfunction\n"
            "function main takes nothing returns nothing\n"
            "  call ExecuteFunc(\"FailingThread\")\n"
            "  call BJassAssert(attempts == 1, \"the failing child stops at division\")\n"
            "  call ExecuteFunc(\"OtherThread\")\n"
            "  call BJassAssert(attempts == 3, \"the other child ran to completion\")\n"
            "  call QuestSetCompleted(CreateQuest(), true)\n"
            "endfunction\n", cases[i].expression);
        T_ASSERT(run_test_jass_error(script, cases[i].error));
        T_ASSERT(level.quests[0].completed);
        G_RemoveQuest(&level.quests[0]);
    }
}
#endif
