#ifdef BZ_TESTS
/* Worm War and Monolith under -loadfile (#1139). Fixed settings, rather than the melee bit,
 * decide whether the map supplies its own computers. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);

static void custom_launch(uint32_t flags) {
    static char config[] =
        "function config takes nothing returns nothing\n"
        "  call SetPlayers(5)\n"
        "  call SetPlayerController(Player(0), MAP_CONTROL_USER)\n"
        "  call SetPlayerController(Player(1), MAP_CONTROL_NEUTRAL)\n"
        "  call SetPlayerController(Player(2), MAP_CONTROL_USER)\n"
        "  call SetPlayerController(Player(3), MAP_CONTROL_USER)\n"
        "  call SetPlayerController(Player(4), MAP_CONTROL_COMPUTER)\n"
        "  call SetPlayerTeam(Player(2), 0)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\nendfunction\n";
    reset_entities();
    setup_test_world();
    T_ASSERT(UI_EnsureFDF("UI\\FrameDef\\GlobalStrings.fdf"));
    mapInfo_t *info = (mapInfo_t *)level.mapinfo;
    info->flags = flags;
    FOR_LOOP(i, 5) info->players[i] = (mapPlayer_t){ .used = true, .playerType = kPlayerTypeHuman };
    info->players[1].playerType = kPlayerTypeNeutral;
    info->players[4].playerType = kPlayerTypeComputer;
    info->players[4].playerName = "Creeps";
    G_ResolveMapPlayers(info);
    FOR_LOOP(i, 5) G_InitMapPlayer(g_edicts + i, info, i);
    T_ASSERT(run_test_jass(config));
    info->mapscript = config;
    G_RunMapConfig();
    info->mapscript = NULL;
    T_ASSERT(level.scriptsConfigured);
}

TEST(wc3_custom_opponent, adjustable_custom_forces_skip_neutrals_and_keep_the_authored_team) {
    custom_launch(use_custom_forces);
    T_EQ(game.clients[1].mapplayer->playerType, kPlayerTypeNeutral);
    T_EQ(game.clients[1].jass.controller, 3);
    T_ASSERT(!G_ScorePlayerEligible(&game.clients[1]));
    T_EQ(game.clients[2].mapplayer->playerType, kPlayerTypeComputer);
    T_EQ(game.clients[2].jass.controller, 1);
    T_EQ(game.clients[2].ps.team, 0);
    T_STREQ(game.clients[2].jass.name, "Fixture Computer (Normal)");
    T_ASSERT(!G_ScorePlayerEligible(&game.clients[3]));
    T_EQ(game.clients[4].jass.controller, 1);
    T_ASSERT(!G_ScorePlayerEligible(&game.clients[4]));
}

TEST(wc3_custom_opponent, fixed_custom_forces_keep_the_maps_computer) {
    custom_launch(use_custom_forces | fixed_player_setting_for_custom_forces);
    T_ASSERT(!G_ScorePlayerEligible(&game.clients[1]));
    T_ASSERT(!G_ScorePlayerEligible(&game.clients[2]));
    T_ASSERT(!G_ScorePlayerEligible(&game.clients[3]));
    T_ASSERT(G_ScorePlayerEligible(&game.clients[4]));
    T_STREQ(game.clients[4].jass.name, "Creeps");
}

TEST(wc3_custom_opponent, without_custom_forces_the_computer_plays_on_a_separate_team) {
    custom_launch(0);
    T_ASSERT(G_ScorePlayerEligible(&game.clients[2]));
    T_EQ(game.clients[2].ps.team, 1);
}
#endif
