#ifdef BZ_TESTS
#include "t_utils.h"

/* A side effect records which operands actually ran, in their evaluation order. `or` binds tighter than `and`, so a
 * false left of `and` skips the whole `or` chain after it. */
TEST(wc3_jass_logic_grouping, a_chain_runs_only_the_operands_retail_runs) {
    static struct {
        cstring_t expression;
        cstring_t result;
        cstring_t trace;
    } const cases[] = {
        { "Side(1, true) or Side(2, true) and Side(3, false)", "false", "13" },
        { "Side(1, false) and Side(2, false) or Side(3, true)", "false", "1" },
        { "Side(1, true) and Side(2, false) or Side(3, true)", "true", "123" },
        { "Side(1, true) and Side(2, true) or Side(3, false)", "true", "12" },
        { "(Side(1, false) and Side(2, false)) or Side(3, true)", "true", "13" },
        { "not Side(1, true) and Side(2, false) or Side(3, true)", "false", "1" },
        { "Side(1, true) and Side(2, false) or Side(3, false) and Side(4, true)", "false", "123" },
        { "Side(1, false) or Side(2, true) and Side(3, true) or Side(4, true)", "true", "123" },
        { "Side(1, true) or (Side(2, true) and Side(3, false))", "true", "1" },
        { "(Side(1, true) or Side(2, true)) and Side(3, false)", "false", "13" },
        { "Side(1, true) and Side(2, false) and Side(3, true)", "false", "12" },
        { "Side(1, false) or Side(2, true) or Side(3, false)", "true", "12" },
    };

    for (size_t i = 0; i < sizeof(cases) / sizeof(cases[0]); ++i) {
        char script[1000];
        snprintf(script, sizeof(script),
            "globals\n"
            "  integer seen = 0\n"
            "endglobals\n"
            "function Side takes integer tag, boolean value returns boolean\n"
            "  set seen = seen * 10 + tag\n"
            "  return value\n"
            "endfunction\n"
            "function Check takes boolean value, boolean expected, integer trace returns nothing\n"
            "  call BJassAssert(seen == trace, \"unexpected operand order for %s\")\n"
            "  call BJassAssert(value == expected, \"unexpected result\")\n"
            "endfunction\n"
            "function main takes nothing returns nothing\n"
            "  call Check(%s, %s, %s)\n"
            "endfunction\n", cases[i].expression, cases[i].expression, cases[i].result, cases[i].trace);
        T_ASSERT(run_test_jass(script));
    }
}
#endif
