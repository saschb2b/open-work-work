#ifdef BZ_TESTS
#include "t_utils.h"

/* Check each operation on its own so a null mismatch cannot hide the empty and non-null controls. */
TEST(wc3_jass_null_strings, native_results_keep_null_distinct_from_empty) {
    static cstring_t const expressions[] = {
        "SubString(\"abcdef\", 7, 9) == null",
        "SubString(\"\", 0, 1) == null",
        "SubString(null, 0, 1) == null",
        "SubString(\"abcdef\", 6, 6) == \"\"",
        "SubString(\"abcdef\", 3, 3) == \"\"",
        "SubString(\"abcdef\", 1, 3) == \"bc\"",
        "StringCase(null, true) == null",
        "StringCase(\"\", false) == null", /* measured with map-text-codes.j; it was taken for "" before (#3472) */
        "StringCase(\"aBc\", true) == \"ABC\"",
        "GetLocalizedString(\"\") == null",
        "GetLocalizedString(\"FixtureNoSuchKey\") == \"FixtureNoSuchKey\"",
    };
    for (size_t i = 0; i < sizeof(expressions) / sizeof(expressions[0]); ++i) {
        char script[350];
        snprintf(script, sizeof(script),
            "function main takes nothing returns nothing\n"
            "  call BJassAssert(%s, \"unexpected string result\")\n"
            "endfunction\n", expressions[i]);
        T_ASSERT(run_test_jass(script));
    }
}

TEST(wc3_jass_null_strings, addition_preserves_null_only_when_both_strings_are_null) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local string n = null\n"
        "  local string empty = \"\"\n"
        "  call BJassAssert(n + n == null, \"two null strings stay null\")\n"
        "  call BJassAssert(\"a\" + n + \"b\" == \"ab\", \"null contributes no characters\")\n"
        "  call BJassAssert(n + empty == \"\", \"null plus an empty string is empty\")\n"
        "  call BJassAssert(empty + n == \"\", \"empty string plus null is empty\")\n"
        "  call BJassAssert(\"a\" + \"b\" == \"ab\", \"ordinary concatenation stays intact\")\n"
        "endfunction\n"));
}
#endif
