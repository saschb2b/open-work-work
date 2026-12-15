#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_jass_food_score, unit_changes_sample_both_peaks_as_unsigned_balances) {
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function CheckFood takes player p, integer used, integer made returns nothing\n"
        "  call BJassAssert(GetPlayerScore(p, PLAYER_SCORE_FOOD_MAXUSED) == used, \"food used peak\")\n"
        "  call BJassAssert(GetPlayerScore(p, PLAYER_SCORE_FOOD_MAXPROD) == made, \"food produced peak\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local player p = Player(0)\n"
        "  local unit u\n"
        "  call SetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_USED, 10)\n"
        "  call SetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_CAP, 20)\n"
        "  call CheckFood(p, 0, 0)\n"
        "  set u = CreateUnit(p, 'hpea', 64., 64., 0.)\n"
        "  call CheckFood(p, 11, 20)\n"
        "  call SetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_USED, -5)\n"
        "  call CheckFood(p, 11, 20)\n"
        "  set u = CreateUnit(p, 'hpea', 128., 64., 0.)\n"
        "  call CheckFood(p, -4, 20)\n"
        "  call RemoveUnit(u)\n"
        "  call CheckFood(p, -4, 20)\n"
        "  call SetPlayerState(p, PLAYER_STATE_RESOURCE_FOOD_USED, 5)\n"
        "  set u = CreateUnit(p, 'hpea', 192., 64., 0.)\n"
        "  call CheckFood(p, -4, 20)\n"
        "endfunction\n"));
}
#endif
