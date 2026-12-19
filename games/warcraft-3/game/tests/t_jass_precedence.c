#ifdef BZ_TESTS
#include "t_utils.h"

/* An expression over the booleans a to d and its value for every combination of them, a changing slowest. */
typedef struct {
    cstring_t expression;
    cstring_t values;
} precedenceLogic_t;

/* An expression over the integers i, j and k or the strings s and t, and the JASS literal it is equal to. */
typedef struct {
    int32_t i, j, k;
    cstring_t expression;
    cstring_t value;
} precedenceNumber_t;

/* The order 1.29.2 binds in, from the loosest: and, or, == and !=, the four orders, + and -, * / and %, a sign or
 * not. Measured with tools/parity/probes/jass-grammar.py, the same in Reign of Chaos and The Frozen Throne. One
 * shared precedence of and and or made `a and b or c` true for every a while c was true. */
TEST(wc3_jass_precedence, or_binds_tighter_than_and_and_a_comparison_tighter_than_both) {
    static precedenceLogic_t const cases[] = {
        { "a and b or c", "00000111" },
        { "a or b and c", "00010101" },
        { "a and b or c and d", "0000000000010101" },
        { "a or b and c or d", "0000011101110111" },
        { "a and b and c or d", "0000000000000111" },
        { "a or b or c and d", "0001010101010101" },
        { "not a and b", "0100" },
        { "not a or b", "1101" },
        { "not a and b or c", "01110000" },
        { "a and not b or c", "00001101" },
        { "a or not b and c", "01000101" },
        { "not not a == b", "1001" },
        { "a == b and c", "01000001" },
        { "a == b or c", "11010111" },
        { "a and b == c", "00001001" },
        { "a or b == c", "10011111" },
        { "a and b == c or d", "0000000011010111" },
        { "a == not b and c", "00010100" },
        { "a == b != c == d", "0110100110010110" },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        uint32_t const rows = (uint32_t)strlen(cases[i].values);
        char calls[2000] = "", script[4000];
        FOR_LOOP(row, rows) {
            size_t const at = strlen(calls);
            uint32_t const bits = rows == 4 ? row << 2 : rows == 8 ? row << 1 : row; /* unused operands are false */
            snprintf(calls + at, sizeof(calls) - at, "  set s = s + Digit(E(%s, %s, %s, %s))\n",
                     bits & 8 ? "true" : "false", bits & 4 ? "true" : "false", bits & 2 ? "true" : "false",
                     bits & 1 ? "true" : "false");
        }
        snprintf(script, sizeof(script),
            "function Digit takes boolean v returns string\n"
            "  if v then\n    return \"1\"\n  endif\n"
            "  return \"0\"\n"
            "endfunction\n"
            "function E takes boolean a, boolean b, boolean c, boolean d returns boolean\n"
            "  return %s\n"
            "endfunction\n"
            "function main takes nothing returns nothing\n"
            "  local string s = \"\"\n"
            "%s"
            "  call BJassAssert(s == \"%s\", \"%s is \" + s)\n"
            "endfunction\n", cases[i].expression, calls, cases[i].values, cases[i].expression);
        T_ASSERT(run_test_jass(script));
    }
}

/* Orders bind tighter than == and !=, and a chain of either groups from the left. `i < j == a` read `i < (j == a)`,
 * which compared a number with a truth value. Signs bind tightest, a plus among them, and % stands with * and /. */
TEST(wc3_jass_precedence, orders_signs_and_remainders_group_as_in_retail) {
    static precedenceNumber_t const cases[] = {
        { 2, 7, 1, "i < j == true", "true" },
        { 7, 2, 1, "i < j == false", "true" },
        { 2, 7, 1, "true == i < j", "true" },
        { 3, 3, 1, "i == j == true", "true" },
        { 2, 7, 1, "i == j == false", "true" },
        { 2, 7, 1, "i == j != true", "true" },
        { 5, 5, 5, "i < j == i > k", "true" },
        { 17, 5, 3, "i < j == i > k", "false" },
        { 2, 3, 5, "i + j == k", "true" },
        { 3, 5, 17, "i < j + k", "true" },
        { 17, 5, 3, "i - j - k", "9" },
        { 17, 5, 3, "i - j + k", "15" },
        { 17, 5, 3, "i / j * k", "9" },
        { 17, 5, 3, "i * j / k", "28" },
        { 100, 7, 3, "i / j / k", "4" },
        { 17, 5, 3, "i - j * k", "2" },
        { 17, 5, 3, "i / j - k", "0" },
        { 7, 2, 0, "-i + j", "-5" },
        { INT32_MIN, 2, 0, "-i / j", "-1073741824" },
        { 7, 2, 0, "i--j", "9" },
        { 7, 2, 0, "i * -j + i", "-7" },
        { 7, 2, 0, "--i", "7" },
        { 7, -7, 0, "-i == j", "true" },
        { 7, 2, 0, "+i", "7" },
        { 7, 2, 0, "i + +j", "9" },
        { 7, 2, 0, "i - +j * 3", "1" },
        { 17, 5, 0, "i % j", "2" },
        { 17, 5, 0, "i%j", "2" },
        { -17, 5, 0, "i % j", "-2" },
        { 17, -5, 0, "i % j", "2" },
        { -17, -5, 0, "i % j", "-2" },
        { 5, 0, 0, "i % j", "0" }, /* by zero: 0, and the thread goes on */
        { -5, 0, 0, "i % j", "0" },
        { 17, 5, 3, "i % j * k", "6" },
        { 17, 5, 3, "i * j % k", "1" },
        { 17, 5, 2, "i / j % k", "1" },
        { 100, 17, 4, "i % j % k", "3" },
        { 17, 5, 3, "i - j % k", "15" },
        { 17, 5, 2, "i % j == k", "true" },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        precedenceNumber_t const *c = &cases[i];
        char script[1000];
        snprintf(script, sizeof(script),
            "function E takes integer i, integer j, integer k returns %s\n"
            "  return %s\n"
            "endfunction\n"
            "function main takes nothing returns nothing\n"
            "  local boolean same = E(0x%x, %d, %d) == (%s)\n"
            "  call BJassAssert(same, \"%s is not %s\")\n"
            "endfunction\n", isalpha((unsigned char)*c->value) ? "boolean" : "integer", c->expression, (unsigned)c->i,
            c->j, c->k, c->value, c->expression, c->value);
        T_ASSERT(run_test_jass(script));
    }
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\n"
                           "  local string s = \"x\"\n  local string t = \"y\"\n"
                           "  call BJassAssert(s + t == \"xy\", \"a sum on the left\")\n"
                           "  call BJassAssert(\"xy\" == s + t, \"a sum on the right\")\n"
                           "endfunction\n"));
}

/* The lowest integer % -1 closes 1.29.2 as the division does, and 1.29.2 does not compile a real beside %. The VM ends
 * the thread rather than make a value up. */
TEST(wc3_jass_precedence, a_remainder_without_a_value_ends_only_its_thread) {
    static struct { cstring_t expression, error; } const cases[] = {
        { "(-2147483647 - 1) % (-1)", "integer division overflow" },
        { "R2I(7.5 % 2.0)", "'%' takes two integers" },
        { "R2I(7.5 % 2)", "'%' takes two integers" },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        char script[1000];
        snprintf(script, sizeof(script),
            "native ExecuteFunc takes string name returns nothing\n"
            "native R2I takes real r returns integer\n"
            "globals\n  integer step = 0\n  integer zero = 0\nendglobals\n"
            "function Child takes nothing returns nothing\n"
            "  set step = 1\n"
            "  set zero = %s\n"
            "  set step = 2\n"
            "endfunction\n"
            "function main takes nothing returns nothing\n"
            "  call ExecuteFunc(\"Child\")\n"
            "  call BJassAssert(step == 1, \"the child stops at the remainder\")\n"
            "  call QuestSetCompleted(CreateQuest(), true)\n"
            "endfunction\n", cases[i].expression);
        T_ASSERT(run_test_jass_error(script, cases[i].error));
        T_ASSERT(level.quests[0].completed);
        G_RemoveQuest(&level.quests[0]);
    }
}
#endif
