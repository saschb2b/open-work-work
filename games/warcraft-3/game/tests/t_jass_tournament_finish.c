#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_jass_tournament_finish, ordinary_match_finish_getters_leave_the_caller_running) {
    T_ASSERT(run_test_jass_reforged(
        "function main takes nothing returns nothing\n"
        "  local real soon = GetTournamentFinishSoonTimeRemaining()\n"
        "  local integer rule = GetTournamentFinishNowRule()\n"
        "  local player winner = GetTournamentFinishNowPlayer()\n"
        "  call BJassAssert(not (soon != 0.0), \"finish-soon time is zero\")\n"
        "  call BJassAssert(rule == 0, \"finish-now rule is zero\")\n"
        "  call BJassAssert(winner == null, \"finish-now player is null\")\n"
        "endfunction\n"));
}
#endif
