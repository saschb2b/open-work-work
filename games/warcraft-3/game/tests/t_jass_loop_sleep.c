#ifdef BZ_TESTS
#include "t_utils.h"

/* The 1.29.2 control in #1922 finishes eight batches in one loop, sleeping after each. */
TEST(wc3_jass_loop_sleep, zero_wait_separates_batches) {
    T_ASSERT(run_test_jass(
        "globals\n"
        "  integer total = 0\n"
        "  integer batches = 0\n"
        "  boolean done = false\n"
        "endglobals\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(done and total == 400000 and batches == 8, \"all batches completed\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local integer batch = 0\n"
        "  loop\n"
        "    exitwhen total >= 400000\n"
        "    set total = total + 1\n"
        "    set batch = batch + 1\n"
        "    if batch == 50000 then\n"
        "      set batches = batches + 1\n"
        "      set batch = 0\n"
        "      call TriggerSleepAction(0.0)\n"
        "    endif\n"
        "  endloop\n"
        "  set done = true\n"
        "endfunction\n"));
    FOR_LOOP(i, 8) {
        level.time += FRAMETIME;
        jass_runevents(level.vm);
        if (jass_rterror_pending(level.vm)) {
            fprintf(stderr, "%s\n", jass_rterror_message(level.vm));
            break;
        }
    }
    if (!jass_rterror_pending(level.vm)) jass_callbyname(level.vm, "Verify", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

TEST(wc3_jass_loop_sleep, resumed_loop_still_stops_if_it_spins) {
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  loop\n"
        "    exitwhen i == 300002\n"
        "    if i == 0 then\n"
        "      call TriggerSleepAction(0.0)\n"
        "    endif\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "endfunction\n"));
    level.time += FRAMETIME;
    jass_runevents(level.vm);
    T_ASSERT(jass_rterror_pending(level.vm));
    T_STREQ(jass_rterror_message(level.vm), "loop iteration limit reached in main; thread ended like retail's op limit");
}
#endif
