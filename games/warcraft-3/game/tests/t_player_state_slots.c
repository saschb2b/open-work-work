#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"

void setup_test_world(void);
bool run_test_jass(cstring_t src);

/* common.j defines player states 0 through 16 and 25. Set food before the upkeep rates it recomputes. */
TEST(wc3_player_state_slots, connected_player_keeps_all_states_across_a_frame) {
    gameClient_t *client = game.clients;
    setup_test_world();
    level.started = level.scriptsStarted = true;
    client->connected = true;
    client->ps.number = 0;
    client->ps.stats[UI_PLAYERSTAT_ENV_PHASE] = 1234;
    client->ps.stats[UI_PLAYERSTAT_CURSOR_INTERACTIONL] = 5678;
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  loop\n"
        "    exitwhen i > 16\n"
        "    call SetPlayerState(Player(0), ConvertPlayerState(i), 100 + i)\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "  call SetPlayerState(Player(0), ConvertPlayerState(25), 125)\n"
        "  call SetPlayerState(Player(0), ConvertPlayerState(17), 44)\n"
        "  call BJassAssert(GetPlayerState(Player(0), ConvertPlayerState(17)) == 0, \"HUD only\")\n"
        "endfunction\n"));
    T_EQ(client->ps.stats[UI_PLAYERSTAT_ENV_PHASE], 1234);
    T_EQ(client->ps.stats[UI_PLAYERSTAT_CURSOR_INTERACTIONL], 5678);
    G_RunFrame();
    T_NE(client->ps.stats[UI_PLAYERSTAT_ENV_PHASE], 1234);
    T_NE(client->ps.stats[UI_PLAYERSTAT_CURSOR_INTERACTIONL], 5678);
    T_EQ(G_PlayerStateValue(0, 16), 116);
    T_EQ(G_PlayerStateValue(0, 25), 125);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local integer i = 0\n"
        "  loop\n"
        "    exitwhen i > 16\n"
        "    call BJassAssert(GetPlayerState(Player(0), ConvertPlayerState(i)) == 100 + i, I2S(i))\n"
        "    set i = i + 1\n"
        "  endloop\n"
        "  call BJassAssert(GetPlayerState(Player(0), ConvertPlayerState(25)) == 125, \"sleep\")\n"
        "endfunction\n"));
}

/* Gross income changes the saved lifetime total exactly once, leaving the published clock alone. */
TEST(wc3_player_state_slots, income_and_sleep_survive_save) {
    PATHSTR path;
    strlcpy(path, Test_TempPath("player-states.bin"), sizeof(path));
    setup_test_world();
    game.clients[0].ps.number = 0;
    T_ASSERT(run_test_jass(
        "function clearStates takes nothing returns nothing\n"
        "  call SetPlayerState(Player(0), PLAYER_STATE_LUMBER_GATHERED, 0)\n"
        "  call SetPlayerState(Player(0), ConvertPlayerState(25), 0)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call SetPlayerState(Player(0), PLAYER_STATE_LUMBER_GATHERED, 70000)\n"
        "  call SetPlayerState(Player(0), ConvertPlayerState(25), 1)\n"
        "endfunction\n"));
    game.clients[0].ps.stats[UI_PLAYERSTAT_ENV_PHASE] = 1234;
    G_PlayerScoreResourceIncome(&game.clients[0].ps, PLAYERSTATE_RESOURCE_LUMBER, 10, 7);
    T_EQ(game.clients[0].ps.stats[UI_PLAYERSTAT_ENV_PHASE], 1234);
    T_ASSERT(WriteGame(path));
    jass_callbyname(level.vm, "clearStates", false);
    T_EQ(G_PlayerStateValue(0, 16), 0);
    T_EQ(G_PlayerStateValue(0, 25), 0);
    T_ASSERT(ReadGame(path));
    T_EQ(G_PlayerStateValue(0, 16), 70010);
    T_EQ(G_PlayerStateValue(0, 25), 1);
}
#endif
