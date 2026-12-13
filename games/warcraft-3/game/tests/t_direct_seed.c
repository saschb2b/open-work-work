#ifdef BZ_TESTS
/* Direct map launch and explicit JASS seeds measured separately in 1.29.2 (#1176). */
#include "test.h"
#include "../g_local.h"
#include "jass/jass.h"

void reset_entities(void);
void setup_test_world(void);
bool run_test_jass(cstring_t src);
bool WriteGame(cstring_t filename);
bool ReadGame(cstring_t filename);

static void seed_launch(bool lobby) {
    reset_entities();
    setup_test_world();
    mapInfo_t *info = (mapInfo_t *)level.mapinfo;
    info->flags = use_custom_forces | fixed_player_setting_for_custom_forces;
    FOR_LOOP(i, 8) {
        info->players[i] = (mapPlayer_t){ .used = true, .lobbyResolved = lobby,
            .playerType = i < 4 ? kPlayerTypeHuman : kPlayerTypeComputer,
            .playerRace = i < 4 ? kPlayerRaceNone : kPlayerRaceNightElf };
    }
    if (!lobby) G_ResolveMapPlayers(info); /* the server clears lobbyResolved when there is no live lobby */
    G_GameOptionsInitMap(info);
    FOR_LOOP(i, MAX_PLAYERS) {
        G_InitMapPlayer(g_edicts + i, info, i);
        game.clients[i].ps.team = i < 4 ? 0 : 1;
    }
    level.setup.forced_start_locations = 0xf0;
    G_GameOptionsAfterConfig();
}

TEST(wc3_direct_seed, monolith_restarts_the_same_races_and_initial_script_stream) {
    FOR_LOOP(attempt, 2) {
        G_SeedRandom(100 + attempt);
        seed_launch(false);
        T_ASSERT(level.setup.map_flags & WC3_MAP_LOCK_RANDOM_SEED);
        T_EQ(game.clients[0].ps.race, 1);
        T_EQ(game.clients[1].ps.race, 3);
        T_EQ(game.clients[2].ps.race, 4);
        T_EQ(game.clients[3].ps.race, 4);
        T_ASSERT(run_test_jass(
            "function main takes nothing returns nothing\n"
            "  local integer i = 1\n"
            "  call BJassAssert(IsMapFlagSet(ConvertMapFlag(32768)), \"locked\")\n"
            "  call BJassAssert(GetRandomInt(0,9999) == 8185, \"main entry\")\n"
            "  loop\n"
            "    exitwhen i == 9\n"
            "    call GetRandomInt(1,100)\n"
            "    set i = i+1\n"
            "  endloop\n"
            "  call BJassAssert(GetRandomInt(0,9999) == 8704, \"after random groups\")\n"
            "  call BJassAssert(GetRandomInt(0,9999) == 7940, \"second\")\n"
            "  call BJassAssert(GetRandomInt(0,9999) == 452, \"third\")\n"
            "  call BJassAssert(GetRandomInt(0,9999) == 7275, \"fourth\")\n"
            "endfunction\n"));
    }
}

TEST(wc3_direct_seed, explicit_seeds_use_one_stream_for_integer_and_real_draws) {
    seed_launch(false);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetRandomSeed(42)\n"
        "  call BJassAssert(GetRandomInt(3,3) == 3, \"constant\")\n"
        "  call BJassAssert(GetRandomInt(0,9999) == 6385, \"first\")\n"
        "  call BJassAssert(GetRandomInt(0,9999) == 1157, \"second\")\n"
        "  call SetRandomSeed(42)\n"
        "  call BJassAssert(R2I(GetRandomReal(0,10000000)) == 9446157, \"real\")\n"
        "  call BJassAssert(GetRandomInt(0,9999) == 1157, \"after real\")\n"
        "  call SetRandomSeed(-8675309)\n"
        "  call BJassAssert(GetRandomInt(-2147483647,2147483647) == -523617127, \"negative seed\")\n"
        "  call SetRandomSeed(98765321)\n"
        "  call BJassAssert(GetRandomInt(-2147483647,2147483647) == 998502921, \"positive seed\")\n"
        "endfunction\n"));
}

TEST(wc3_direct_seed, save_restores_the_next_two_draws_and_lobby_disables_the_lock) {
    cstring_t path = Test_TempPath("wc3-direct-seed.bin");
    seed_launch(false);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call SetRandomSeed(42)\n"
        "  call GetRandomInt(0,9999)\n"
        "endfunction\n"
        "function disturb takes nothing returns nothing\n"
        "  call SetRandomSeed(7)\n"
        "  call GetRandomInt(0,9999)\n"
        "endfunction\n"));
    T_ASSERT(WriteGame(path));
    jass_callbyname(level.vm, "disturb", false);
    level.setup.map_flags = 0;
    T_ASSERT(ReadGame(path));
    remove(path);
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(IsMapFlagSet(ConvertMapFlag(32768)), \"restored flag\")\n"
        "  call BJassAssert(GetRandomInt(0,9999) == 1157, \"restored next\")\n"
        "  call BJassAssert(GetRandomInt(0,9999) == 3499, \"restored third\")\n"
        "endfunction\n"));
    seed_launch(true);
    T_EQ(level.setup.map_flags, 0u);
    T_ASSERT(!level.setup.direct_random);
    T_ASSERT(WriteGame(path));
    level.setup.direct_random = true;
    T_ASSERT(ReadGame(path));
    remove(path);
    T_ASSERT(!level.setup.direct_random);
}

static bool seed_external(void) { return true; }

TEST(wc3_direct_seed, external_seeds_and_campaign_sessions_keep_the_simulation_generator) {
    setup_test_world();
    __typeof__(globals.ExternalActive) saved = globals.ExternalActive;
    G_SeedRandom(4242);
    int const expected = G_Rand();
    G_SeedRandom(4242);
    globals.ExternalActive = seed_external;
    G_GameOptionsInitMap(level.mapinfo);
    globals.ExternalActive = saved;
    T_ASSERT(!level.setup.direct_random);
    T_EQ(level.setup.map_flags, 0u);
    T_EQ(G_Rand(), expected);
    level.setup.campaign_session = true;
    G_GameOptionsInitMap(level.mapinfo);
    T_ASSERT(!level.setup.direct_random);
    T_EQ(level.setup.map_flags, 0u);
}
#endif
