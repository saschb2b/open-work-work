#ifdef BZ_TESTS
#include "t_utils.h"

TEST(wc3_script_sight, hidden_footman_follows_terrain_for_ordinary_viewers) {
    reset_entities();
    setup_test_world();
    G_FowInit();
    G_FowConnectPlayer(0);
    G_FowConnectPlayer(1);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local unit u = CreateUnit(Player(0), 'hfoo', 512, 512, 0)\n"
        "  call ShowUnit(u, false)\n"
        "  call BJassAssert(IsUnitHidden(u), \"hidden\")\n"
        "  call SetFogStateRadius(Player(0), FOG_OF_WAR_VISIBLE, 512, 512, 256, false)\n"
        "  call BJassAssert(IsVisibleToPlayer(512, 512, Player(0)), \"owner sees terrain\")\n"
        "  call BJassAssert(IsUnitVisible(u, Player(0)), \"owner has sight\")\n"
        "  call BJassAssert(not IsUnitVisible(u, Player(1)), \"enemy lacks sight\")\n"
        "  call SetFogStateRadius(Player(1), FOG_OF_WAR_VISIBLE, 512, 512, 256, false)\n"
        "  call BJassAssert(IsUnitVisible(u, Player(1)), \"enemy has sight\")\n"
        "  call SetFogStateRadius(Player(1), FOG_OF_WAR_FOGGED, 512, 512, 256, false)\n"
        "  call BJassAssert(not IsUnitVisible(u, Player(1)), \"enemy lost sight\")\n"
        "  call FogEnable(false)\n"
        "  call FogMaskEnable(false)\n"
        "  call BJassAssert(IsUnitVisible(u, Player(1)) and IsUnitHidden(u), \"disabled fog\")\n"
        "endfunction\n"));
    G_FowShutdown();
}
#endif
