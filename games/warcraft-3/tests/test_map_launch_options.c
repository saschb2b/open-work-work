/*
 * test_map_launch_options.c — a lobby's Advanced Options through a whole map launch (issue #555): the host's
 * `lobby_options` line reaches the game's map flags through SV_ApplyLobbySettings, and Random Races plays every slot
 * as a Random one. Each option's effect in the game is games/warcraft-3/game/tests/t_lobby_options.c.
 *
 * A process_ test: `make test-wc3-map-launch` runs it in its own process (see test_map_launch.c).
 */
#include "client/client.h"
#include "server/server.h"
#include "shared/test.h"
#include "common/mapinfo.h"
#include "common/game_options.h"

bool G_TestLaunchedRace(uint32_t number, uint32_t *race, uint32_t *shown, bool *random);
bool G_TestLaunchedMapFlags(uint32_t *flags);

#define LO_OPTIONS (WC3_GAME_OPTIONS_DEFAULT | WC3_MAP_RANDOM_RACES) // map flags; the defaults with Random Races

/* Both slots chose Orc; with Random Races each plays as a Random slot does (test_map_launch.c's
 * random_race_becomes_a_race_at_start): one of the four races, its loading screen showing Random. The options word the
 * host published is what IsMapFlagSet answers, and the start countdown keeps the options as they were at Start. */
TEST(process_map_launch, options_reach_the_game_and_random_races_draw_each_race) {
    cstring_t map = "Maps/Launch-lobby.w3m";
    uint32_t race, shown, flags = 0;
    bool random;

    T_ASSERT(SV_StartLocalLobby(map));
    Cmd_ExecuteString("lobby_config 2 4 Launch");
    Cmd_ExecuteString("lobby_options 0x40648");
    T_EQ(svs.lobby.options, LO_OPTIONS);
    svs.lobby.starting = true;
    Cmd_ExecuteString("lobby_options 0");
    T_EQ(svs.lobby.options, LO_OPTIONS);
    svs.lobby.starting = false;
    Cmd_ExecuteString("lobby_slot 0 1 0 1 2 0 0 1 100 \"Host\"");
    Cmd_ExecuteString("lobby_slot 1 1 1 2 2 1 1 1 100 \"Computer (Normal)\"");
    Cmd_ExecuteString("lobby_slot 2 1 2 3 0 0 2 1 100 \"Closed\"");
    Cmd_ExecuteString("lobby_slot 3 1 3 0 0 0 3 1 100 \"Open\"");
    SV_Map(map);

    T_EQ(sv.state, ss_game);
    T_ASSERT(G_TestLaunchedMapFlags(&flags));
    T_EQ(flags & LO_OPTIONS, LO_OPTIONS);
    FOR_LOOP(p, 2) {
        T_ASSERT(G_TestLaunchedRace(p, &race, &shown, &random));
        T_ASSERT(race >= kPlayerRaceHuman && race <= kPlayerRaceNightElf);
        T_ASSERT(random);
    }
}
