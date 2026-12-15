#ifdef BZ_TESTS
#include "t_utils.h"

/* A dynamic lookup miss leaves the caller running. A case-sensitive hit runs before the caller continues. */
TEST(wc3_jass_execute_func, optional_target_names_leave_the_caller_running) {
    static cstring_t const misses[] = { "\"NoSuchFunction\"", "null", "\"\"", "\"EXECUTETARGET\"" };

    for (size_t i = 0; i < sizeof(misses) / sizeof(misses[0]); ++i) {
        char script[840];
        snprintf(script, sizeof(script),
            "native ExecuteFunc takes string name returns nothing\n"
            "globals\n"
            "  integer calls = 0\n"
            "endglobals\n"
            "function ExecuteTarget takes nothing returns nothing\n"
            "  set calls = calls + 1\n"
            "endfunction\n"
            "function main takes nothing returns nothing\n"
            "  call ExecuteFunc(%s)\n"
            "  call BJassAssert(calls == 0, \"a lookup miss starts no target\")\n"
            "  call ExecuteFunc(\"ExecuteTarget\")\n"
            "  call BJassAssert(calls == 1, \"an exact match runs before returning\")\n"
            "endfunction\n", misses[i]);
        T_ASSERT(run_test_jass(script));
    }
}

TEST(wc3_jass_execute_func, a_missing_direct_call_still_reports_an_error) {
    bool const loaded = run_test_jass("function main takes nothing returns nothing\nendfunction\n");
    T_ASSERT(loaded);
    if (!loaded)
        return;
    jass_callbyname(level.vm, "MissingDirectFunction", false);
    T_ASSERT(jass_rterror_pending(level.vm));
    T_STREQ(jass_rterror_message(level.vm), "unknown function: MissingDirectFunction");
}
#endif
