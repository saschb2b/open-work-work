#ifdef BZ_TESTS
#include "t_utils.h"

/* A side effect records which operands actually ran, in their evaluation order. Fix (#3036): the second case was true
 * after 1 and 3 here, the two operators sharing one precedence; 1.29.2 asks operand 1 alone. */
TEST(wc3_jass_logic_grouping, chains_short_circuit_in_left_to_right_groups) {
    static struct {
        cstring_t expression;
        cstring_t result;
        cstring_t trace;
    } const cases[] = {
        { "Side(1, true) or Side(2, true) and Side(3, false)", "false", "13" },
        { "Side(1, false) and Side(2, false) or Side(3, true)", "false", "1" },
        { "Side(1, true) and Side(2, false) or Side(3, true)", "true", "123" },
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

/* `or` binds tighter than `and` in 1.29.2 (jass-precedence.j, #3036): each expression's value for every combination of
 * its operands, a changing slowest, as 1.29.2 printed it. */
TEST(wc3_jass_logic_grouping, or_binds_tighter_than_and) {
    static struct {
        cstring_t expression, values;
    } const cases[] = {
        { "V(4) and V(2) or V(1)", "00000111" },
        { "V(4) or V(2) and V(1)", "00010101" },
        { "not V(4) and V(2) or V(1)", "01110000" },
        { "not V(4) or V(2) and V(1)", "01010001" },
        { "V(8) and V(4) or V(2) and V(1)", "0000000000010101" },
        { "V(8) or V(4) and V(2) or V(1)", "0000011101110111" },
        { "V(8) and V(4) and V(2) or V(1)", "0000000000000111" },
    };

    FOR_LOOP(i, sizeof(cases) / sizeof(cases[0])) {
        char script[1400];
        snprintf(script, sizeof(script),
            "globals\n"
            "  integer bits = 0\n"
            "  string values = \"\"\n"
            "endglobals\n"
            "function V takes integer place returns boolean\n"
            "  return bits / place - bits / place / 2 * 2 == 1\n"
            "endfunction\n"
            "function main takes nothing returns nothing\n"
            "  loop\n"
            "    exitwhen bits == %u\n"
            "    if %s then\n"
            "      set values = values + \"1\"\n"
            "    else\n"
            "      set values = values + \"0\"\n"
            "    endif\n"
            "    set bits = bits + 1\n"
            "  endloop\n"
            "  call BJassAssert(values == \"%s\", \"%s is \" + values)\n"
            "endfunction\n", (unsigned)strlen(cases[i].values), cases[i].expression, cases[i].values, cases[i].expression);
        T_ASSERT(run_test_jass(script));
    }
}
#endif
