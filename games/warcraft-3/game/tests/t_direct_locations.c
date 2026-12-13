#ifdef BZ_TESTS
/* Lost Temple with ForcePlayerStartLocation added to config(), read at main entry in retail 1.29.2. */
#include "test.h"
#include "../g_local.h"

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);

static void direct_locations(uint32_t forced, int32_t human, int32_t computer) {
    reset_entities();
    setup_test_world();
    mapInfo_t *info = (mapInfo_t *)level.mapinfo;
    info->flags = melee_map;
    FOR_LOOP(i, 4) {
        info->players[i] = (mapPlayer_t){ .used = true, .playerType = kPlayerTypeHuman,
            .playerRace = (playerRace_t)(i + 1), .startingPosition = { 100.0f + i * 50.0f, 200.0f } };
    }
    G_ResolveMapPlayers(info);
    G_GameOptionsInitMap(info);
    FOR_LOOP(i, MAX_PLAYERS) {
        G_InitMapPlayer(g_edicts + i, info, i);
        game.clients[i].ps.team = 0;
    }
    level.setup.forced_start_locations = forced;
    G_GameOptionsAfterConfig();
    T_EQ(game.clients[0].ps.start_location, human);
    T_EQ(game.clients[1].ps.start_location, computer);
    T_EQ(game.clients[2].ps.start_location, 2);
    T_EQ(game.clients[3].ps.start_location, 3);
    T_EQ(game.clients[4].ps.start_location, -1);
    T_FEQ(game.clients[0].camera.state.position.x, info->players[human].startingPosition.x, 0.001f);
    T_FEQ(game.clients[1].ps.vieworigin.x, info->players[computer].startingPosition.x, 0.001f);
}

TEST(wc3_direct_locations, unforced_and_forced_seats_leave_empty_locations_readable) {
    direct_locations(0, 1, 0);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(GetPlayerStartLocation(Player(0)) == 1, \"human\")\n"
        "  call BJassAssert(GetPlayerStartLocation(Player(1)) == 0, \"computer\")\n"
        "endfunction\n"));
    direct_locations(1, 0, 2);
    direct_locations(2, 2, 1);
    direct_locations(3, 0, 1);
    direct_locations(4, 1, 3);
    direct_locations(12, 1, 0);
}

/* Monolith without the four ForcePlayerStartLocation calls. Joining all five to the same team
 * changes which permutation is used for the last four players. */
TEST(wc3_direct_locations, each_occupied_team_shuffles_the_remaining_locations_once) {
    int32_t const expected[2][4] = { { 6, 7, 1, 0 }, { 3, 7, 4, 1 } };
    FOR_LOOP(joined, 2) {
        reset_entities();
        setup_test_world();
        mapInfo_t *info = (mapInfo_t *)level.mapinfo;
        info->flags = use_custom_forces | fixed_player_setting_for_custom_forces;
        FOR_LOOP(i, 8) info->players[i] = (mapPlayer_t){ .used = true,
            .playerType = i < 4 ? kPlayerTypeHuman : kPlayerTypeComputer,
            .playerRace = i < 4 ? kPlayerRaceNone : kPlayerRaceNightElf };
        G_ResolveMapPlayers(info);
        G_GameOptionsInitMap(info);
        FOR_LOOP(i, MAX_PLAYERS) {
            G_InitMapPlayer(g_edicts + i, info, i);
            game.clients[i].ps.team = !joined && i >= 4;
        }
        G_GameOptionsAfterConfig();
        T_EQ(game.clients[0].ps.start_location, 2);
        FOR_LOOP(i, 4) T_EQ(game.clients[i + 4].ps.start_location, expected[joined][i]);
    }
}
#endif
