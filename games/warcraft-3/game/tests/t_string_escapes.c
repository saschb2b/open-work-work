#ifdef BZ_TESTS
/* What a script's string literal says (#3364): each escape is one character, read once with the script, and any other
 * escape stops the script. Measured in 1.29.2 with tools/parity/probes/string-escapes.j and string-escape-unknown.j. */
#include "t_utils.h"

TEST(wc3_string_escapes, each_is_one_character_from_the_literal_on) {
    T_ASSERT(run_test_jass(
        "globals\n"
        "  constant string PATH = \"c\\\\d\"\n"
        "  string array udg_texts\n"
        "endglobals\n"
        "function Same takes string s returns string\n"
        "  return s\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local string two = \"\\\\\" + \"\\\\\"\n"
        "  local hashtable table = InitHashtable()\n"
        "  call BJassAssert(StringLength(\"\\n\\r\\t\\b\\f\\\"\\\\\") == 7, \"every escape is one character\")\n"
        "  call BJassAssert(SubString(\"a\\nb\", 1, 2) == \"\\n\", \"cut out\")\n"
        "  call BJassAssert(\"a\\nb\" == \"a\nb\", \"the same as a line break in the literal\")\n"
        "  call BJassAssert(StringHash(\"\\n\") == 1188730162, \"hash of a line break\")\n"
        "  call BJassAssert(StringHash(\"\\\\n\") == 2020834255, \"hash of a backslash and an n\")\n"
        "  call BJassAssert(\"\\\\\" + \"n\" != \"\\n\", \"a joined backslash and n are no line break\")\n"
        "  call BJassAssert(StringLength(two) == 2, \"joined backslashes stay two\")\n"
        "  set udg_texts[3] = two + \"\\\"\"\n"
        "  call BJassAssert(StringLength(Same(Same(udg_texts[3]))) == 3, \"stored and handed on\")\n"
        "  call SaveStr(table, 1, 2, two)\n"
        "  call BJassAssert(StringLength(LoadStr(table, 1, 2)) == 2, \"in a hashtable\")\n"
        "  call BJassAssert(StringLength(SubString(\"\\\\\\\\\\\\\\\\\", 1, 3)) == 2, \"cut from four\")\n"
        "  call BJassAssert(StringLength(PATH) == 3, \"a constant\")\n"
        "  call BJassAssert(S2I(\"\\t12\") == 12, \"a number after a tab\")\n"
        "endfunction\n"));
}

/* An apostrophe, a slash, a digit, a capital letter and an x are no escapes of the language. */
TEST(wc3_string_escapes, any_other_escape_stops_the_script) {
    static cstring_t const none[] = { "\\q", "\\'", "\\/", "\\0", "\\101", "\\x41", "\\N" };
    FOR_LOOP(i, sizeof(none) / sizeof(*none)) {
        char script[128];
        snprintf(script, sizeof(script), "function main takes nothing returns nothing\n"
                 "  local string s = \"a%sb\"\nendfunction\n", none[i]);
        T_ASSERT(!run_test_jass(script));
    }
}
#endif
