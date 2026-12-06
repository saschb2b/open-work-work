/*
 * test_editor_script_keywords.c - jass_check (games/warcraft-3/jass/jcheck.c) and the parser the VM shares with it
 * refuse a JASS keyword where a declaration takes its name, as Warcraft III 1.29.2 refuses the script. KGS TD, a map
 * the editor saved, named a parameter and a local `code`; World Editor's check passed it, the game did not compile
 * the script, and its lobby had no player slots (docs/editor/script.md).
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/jass/jass_api.h"

#define TSK_ERRORS 8 // errors a test keeps; a parse error stops its source at the first

static handle_t TSK_Alloc(long size) { return calloc(1, (size_t)size); }

/* A keyword as the name of a parameter, a local, a global or a function is World Editor's Expected a variable name
 * or Expected a function name at its line; a type keyword where a type goes still parses. */
TEST(editor, jass_check_refuses_keywords_as_declared_names) {
    static cstring_t const base = "type unit extends handle\nnative Run takes code c returns nothing\n";
    static struct {
        cstring_t script;
        uint32_t count;
        jassCheckCode_t code;
        uint32_t line;
    } const cases[] = {
        { "function A takes code c, string s returns string\nreturn s\nendfunction\n", 0 },
        { "\nfunction Load takes integer pid, string code returns boolean\nreturn true\nendfunction\n", 1,
          JASS_ERR_EXP_VAR_NAME, 2 },
        { "function A takes nothing returns nothing\nlocal string code = \"\"\nendfunction\n", 1,
          JASS_ERR_EXP_VAR_NAME, 2 },
        { "globals\ninteger integer = 0\nendglobals\n", 1, JASS_ERR_EXP_VAR_NAME, 2 },
        { "function A takes boolean returns nothing\nendfunction\n", 1, JASS_ERR_EXP_VAR_NAME, 1 },
        { "function handle takes nothing returns nothing\nendfunction\n", 1, JASS_ERR_EXP_FUNC_NAME, 1 },
    };
    jass_sethost(&(jassHost_t){ .MemAlloc = TSK_Alloc, .MemFree = free });
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        jassSource_t const src[2] = { { base, (uint32_t)strlen(base) },
                                      { cases[i].script, (uint32_t)strlen(cases[i].script) } };
        jassCheckError_t errors[TSK_ERRORS];
        uint32_t const n = jass_check(src, 2, errors, TSK_ERRORS);
        T_EQ(n, cases[i].count);
        if (!n || n != cases[i].count) continue;
        T_EQ(errors[0].code, cases[i].code);
        T_EQ(errors[0].source, 1);
        T_EQ(errors[0].line, cases[i].line);
    }
}
