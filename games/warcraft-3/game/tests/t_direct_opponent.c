#ifdef BZ_TESTS
/* Lost Temple with its melee triggers replaced still seats a computer before main in 1.29.2 (#1123). */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);

static void direct_slots(uint32_t flags, uint32_t computer) {
    static char config[] =
        "function config takes nothing returns nothing\n"
        "  call SetPlayers(4)\n"
        "  call SetPlayerController(Player(0), MAP_CONTROL_USER)\n"
        "  call SetPlayerController(Player(1), MAP_CONTROL_USER)\n"
        "  call SetPlayerController(Player(2), MAP_CONTROL_USER)\n"
        "  call SetPlayerController(Player(3), MAP_CONTROL_USER)\n"
        "  call SetPlayerTeam(Player(1), 0)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\nendfunction\n";
    reset_entities();
    setup_test_world();
    T_ASSERT(UI_EnsureFDF("UI\\FrameDef\\GlobalStrings.fdf"));
    mapInfo_t *info = (mapInfo_t *)level.mapinfo;
    info->flags = flags;
    FOR_LOOP(i, 4) info->players[i] = (mapPlayer_t){ .used = true, .playerType = kPlayerTypeHuman };
    if (computer < 4) info->players[computer].playerType = kPlayerTypeComputer;
    G_ResolveMapPlayers(info);
    FOR_LOOP(i, 4) G_InitMapPlayer(g_edicts + i, info, i);
    T_ASSERT(run_test_jass(config));
    info->mapscript = config;
    G_RunMapConfig();
    info->mapscript = NULL;
    T_ASSERT(level.scriptsConfigured);
}

TEST(wc3_direct_opponent, lost_temple_seats_one_normal_opponent_before_scores) {
    direct_slots(melee_map, MAX_PLAYERS);
    gameClient_t const *cpu = &game.clients[1];
    T_ASSERT(G_IsSinglePlayer());
    T_EQ(cpu->mapplayer->playerType, kPlayerTypeComputer);
    T_EQ(cpu->jass.controller, 1);
    T_EQ(cpu->jass.ai_difficulty, WC3_AI_DIFFICULTY_NORMAL);
    T_STREQ(cpu->jass.name, "Fixture Computer (Normal)");
    T_ASSERT(cpu->ps.team != game.clients[0].ps.team);
    T_ASSERT(G_ScorePlayerEligible(&game.clients[0]));
    T_ASSERT(G_ScorePlayerEligible(cpu));
    T_ASSERT(!G_ScorePlayerEligible(&game.clients[2]));
    T_ASSERT(!G_ScorePlayerEligible(&game.clients[3]));
}

TEST(wc3_direct_opponent, fixed_settings_leave_other_users_empty) {
    /* Changing only the fixed settings bit on Lost Temple (0x9c1e to 0x9c3e) removed the opponent. */
    direct_slots(melee_map | fixed_player_setting_for_custom_forces, MAX_PLAYERS);
    T_EQ(game.clients[1].mapplayer->playerType, kPlayerTypeNone);
    T_EQ(game.clients[1].jass.controller, 0);
    T_ASSERT(!G_ScorePlayerEligible(&game.clients[1]));
}

TEST(wc3_direct_opponent, a_computer_in_the_map_does_not_add_a_third_player) {
    direct_slots(melee_map, 2);
    T_EQ(game.clients[1].mapplayer->playerType, kPlayerTypeComputer);
    T_EQ(game.clients[2].mapplayer->playerType, kPlayerTypeNone);
    T_ASSERT(!G_ScorePlayerEligible(&game.clients[2]));
}
#endif
