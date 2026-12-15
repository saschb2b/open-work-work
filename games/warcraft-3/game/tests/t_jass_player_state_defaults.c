#ifdef BZ_TESTS
#include "t_utils.h"

/* Use map initialization because a fixture's zeroed client bypasses the state defaults. */
TEST(wc3_jass_player_state_defaults, starts_neutral_and_placed_and_records_actual_results) {
    mapInfo_t *map;
    setup_test_world();
    map = (mapInfo_t *)level.mapinfo;
    map->players[0] = (mapPlayer_t){ .used = true, .playerType = kPlayerTypeHuman };
    map->players[1] = (mapPlayer_t){ .used = true, .playerType = kPlayerTypeComputer };
    G_InitMapPlayer(g_edicts, map, 0);
    G_InitMapPlayer(g_edicts + 1, map, 1);
    G_InitMapPlayer(g_edicts + 2, map, 2);
    G_InitMapPlayer(g_edicts + PLAYER_NEUTRAL_PASSIVE, map, PLAYER_NEUTRAL_PASSIVE);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local playerstate result = ConvertPlayerState(0)\n"
        "  local playerstate placed = ConvertPlayerState(9)\n"
        "  call BJassAssert(GetPlayerState(Player(0), result) == 3, \"starts neutral\")\n"
        "  call BJassAssert(GetPlayerState(Player(0), placed) == 1, \"starts placed\")\n"
        "  call BJassAssert(GetPlayerState(Player(1), placed) == 1, \"computer starts placed\")\n"
        "  call BJassAssert(GetPlayerState(Player(2), placed) == 0, \"vacant slot starts unplaced\")\n"
        "  call BJassAssert(GetPlayerState(Player(27), placed) == 0, \"neutral starts unplaced\")\n"
        "  call BJassAssert(GetPlayerState(Player(0), ConvertPlayerState(6)) == 100, \"food ceiling\")\n"
        "  call BJassAssert(GetPlayerState(Player(0), ConvertPlayerState(11)) == 0, \"observer flag\")\n"
        "  call SetPlayerStartLocation(Player(2), 0)\n"
        "  call BJassAssert(GetPlayerState(Player(2), placed) == 0, \"setting a location leaves it unplaced\")\n"
        "  call ForcePlayerStartLocation(Player(2), 0)\n"
        "  call BJassAssert(GetPlayerState(Player(2), placed) == 1, \"forcing placement places it\")\n"
        "  call RemovePlayer(Player(0), ConvertPlayerGameResult(0))\n"
        "  call RemovePlayer(Player(1), ConvertPlayerGameResult(1))\n"
        "  call BJassAssert(GetPlayerState(Player(0), result) == 0, \"victory is stored\")\n"
        "  call BJassAssert(GetPlayerState(Player(1), result) == 1, \"defeat is stored\")\n"
        "endfunction\n"));
}

/* config can add a computer to a slot the W3I did not seat, as on the two-player probe map. */
TEST(wc3_jass_player_state_defaults, starts_placed_after_config_seats_a_computer) {
    char config_marker[] = "function config";
    mapInfo_t *map;
    setup_test_world();
    map = (mapInfo_t *)level.mapinfo;
    G_InitMapPlayer(g_edicts + 1, map, 1);
    map->mapscript = config_marker;
    T_ASSERT(run_test_jass(
        "function config takes nothing returns nothing\n"
        "  call SetPlayerController(Player(1), MAP_CONTROL_COMPUTER)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "endfunction\n"
        "function Verify takes nothing returns nothing\n"
        "  call BJassAssert(GetPlayerState(Player(1), ConvertPlayerState(9)) == 1, \"config placed the computer\")\n"
        "endfunction\n"));
    G_RunMapConfig();
    map->mapscript = NULL;
    jass_callbyname(level.vm, "Verify", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
}

/* The script sees the percent removed while the economy credits the percent kept. */
TEST(wc3_jass_player_state_defaults, upkeep_reports_the_tax_and_keeps_computed_income) {
    gameClient_t *client = game.clients;
    setup_test_world();
    G_InitMapPlayer(g_edicts, level.mapinfo, 0);
    T_ASSERT(run_test_jass(
        "function CheckRates takes integer gold, integer lumber returns nothing\n"
        "  call BJassAssert(GetPlayerState(Player(0), ConvertPlayerState(13)) == gold, \"gold tax\")\n"
        "  call BJassAssert(GetPlayerState(Player(0), ConvertPlayerState(14)) == lumber, \"lumber tax\")\n"
        "endfunction\n"
        "function HighUpkeep takes nothing returns nothing\n"
        "  call SetPlayerState(Player(0), ConvertPlayerState(5), 81)\n"
        "  call CheckRates(60, 0)\n"
        "endfunction\n"
        "function ResetRates takes nothing returns nothing\n"
        "  call SetPlayerState(Player(0), ConvertPlayerState(5), -3)\n"
        "  call CheckRates(0, 0)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local player p = Player(0)\n"
        "  local playerstate food = ConvertPlayerState(5)\n"
        "  call CheckRates(0, 0)\n"
        "  call SetPlayerState(p, ConvertPlayerState(4), 40)\n"
        "  call SetPlayerState(p, food, 50)\n"
        "  call CheckRates(0, 0)\n"
        "  call SetPlayerState(p, food, 51)\n"
        "  call CheckRates(30, 0)\n"
        "  call SetPlayerState(p, food, 80)\n"
        "  call CheckRates(30, 0)\n"
        "endfunction\n"));
    T_EQ(G_ApplyResourceIncome(&client->ps, PLAYERSTATE_RESOURCE_GOLD, 10), 7);
    T_EQ(G_ApplyResourceIncome(&client->ps, PLAYERSTATE_RESOURCE_LUMBER, 10), 10);
    jass_callbyname(level.vm, "HighUpkeep", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(G_ApplyResourceIncome(&client->ps, PLAYERSTATE_RESOURCE_GOLD, 10), 4);
    T_EQ(G_ApplyResourceIncome(&client->ps, PLAYERSTATE_RESOURCE_LUMBER, 10), 10);
    jass_callbyname(level.vm, "ResetRates", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(G_ApplyResourceIncome(&client->ps, PLAYERSTATE_RESOURCE_GOLD, 10), 10);
}

/* Manual setters read back the tax and apply it until food used changes. */
TEST(wc3_jass_player_state_defaults, manual_upkeep_rates_round_trip_and_apply_the_tax) {
    gameClient_t *client = game.clients;
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function ChangeFood takes nothing returns nothing\n"
        "  call SetPlayerState(Player(0), ConvertPlayerState(5), 55)\n"
        "  call BJassAssert(GetPlayerState(Player(0), ConvertPlayerState(13)) == 30, \"food recalculates gold tax\")\n"
        "  call BJassAssert(GetPlayerState(Player(0), ConvertPlayerState(14)) == 0, \"food recalculates lumber tax\")\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  local player p = Player(0)\n"
        "  local playerstate gold = ConvertPlayerState(13)\n"
        "  local playerstate lumber = ConvertPlayerState(14)\n"
        "  call SetPlayerState(p, gold, 70)\n"
        "  call SetPlayerState(p, lumber, 60)\n"
        "  call SetPlayerState(p, ConvertPlayerState(4), 40)\n"
        "  call BJassAssert(GetPlayerState(p, gold) == 70, \"manual gold tax survives food cap changes\")\n"
        "  call BJassAssert(GetPlayerState(p, lumber) == 60, \"manual lumber tax survives food cap changes\")\n"
        "endfunction\n"));
    T_EQ(G_ApplyResourceIncome(&client->ps, PLAYERSTATE_RESOURCE_GOLD, 10), 3);
    T_EQ(G_ApplyResourceIncome(&client->ps, PLAYERSTATE_RESOURCE_LUMBER, 10), 4);
    jass_callbyname(level.vm, "ChangeFood", false);
    T_ASSERT(!jass_rterror_pending(level.vm));
    T_EQ(G_ApplyResourceIncome(&client->ps, PLAYERSTATE_RESOURCE_GOLD, 10), 7);
    T_EQ(G_ApplyResourceIncome(&client->ps, PLAYERSTATE_RESOURCE_LUMBER, 10), 10);
}

/* A tax-side subscription crosses once, with its income-side observation preserved across saves. */
TEST(wc3_jass_player_state_defaults, upkeep_threshold_only_crosses_once_across_reload) {
    cstring_t const filename = Test_TempPath("wc3-upkeep-limit.bin");
    event_t *registration = NULL;
    uint32_t write;
    reset_entities();
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  local player p = Player(0)\n"
        "  call TriggerRegisterPlayerStateEvent(CreateTrigger(), p, ConvertPlayerState(13), GREATER_THAN_OR_EQUAL, 30.0)\n"
        "endfunction\n"));
    game.clients[0].ps.stats[PLAYERSTATE_RESOURCE_FOOD_USED] = 51;
    G_RecomputePlayerUpkeep(&game.clients[0]);
    FOR_EACH_EVENT(evt) if (evt->type == EVENT_PLAYER_STATE_LIMIT) registration = evt;
    T_NOT_NULL(registration);
    if (!registration) return;
    T_EQ(registration->limit_seen, 100.0f);
    T_ASSERT(WriteGame(filename));
    T_ASSERT(ReadGame(filename));
    write = level.events.write;
    G_CheckPlayerStateEvents();
    T_EQ(level.events.write, write + 1);
    T_EQ(registration->limit_seen, 70.0f);
    G_RunEvents();
    T_ASSERT(WriteGame(filename));
    registration->limit_seen = 100.0f;
    T_ASSERT(ReadGame(filename));
    T_EQ(registration->limit_seen, 70.0f);
    write = level.events.write;
    G_CheckPlayerStateEvents();
    T_EQ(level.events.write, write);
    remove(filename);
}
#endif
