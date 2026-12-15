#ifdef BZ_TESTS
#include "t_utils.h"

/* Observe the last committed store after the script thread stops, as in #1922. */
static bool work_counter(cstring_t calls, int expected) {
    char src[1024];
    snprintf(src, sizeof(src),
        "globals\n"
        "  integer count = 0\n"
        "endglobals\n"
        "function Batch takes integer n returns nothing\n"
        "  local integer i = 0\n"
        "  loop\n"
        "    exitwhen i >= n\n"
        "    set i = i + 1\n"
        "    set count = count + 1\n"
        "  endloop\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(count == %d, I2S(count))\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "%s\n"
        "endfunction\n", expected, calls);
    if (!run_test_jass_error(src, "loop iteration limit reached in Batch; thread ended like retail's op limit"))
        return false;
    jass_rterror_clear(level.vm);
    jass_callbyname(level.vm, "Verify", false);
    if (jass_rterror_pending(level.vm)) fprintf(stderr, "counter: %s\n", jass_rterror_message(level.vm));
    return !jass_rterror_pending(level.vm);
}

TEST(wc3_jass_work, one_loop) {
    T_ASSERT(work_counter("call Batch(400000)", 157894));
}

TEST(wc3_jass_work, calls_share_work) {
    T_ASSERT(work_counter("call Batch(100000)\ncall Batch(100000)", 157893));
}
#endif
