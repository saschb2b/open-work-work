/*
 * test_map_launch_names.c — the names of the slots nobody plays through a whole map launch. 1.29.2's GetPlayerName
 * says "Player 3" for an empty slot, the map's own slot name never (Tree Tag 6.94's Status board lists "Player 2" to
 * "Player 12" where its W3I says "Tony"), and "Player 25" for Neutral Hostile; a computer is its lobby name. Ours
 * named them "Open" and "Closed" after the lobby's labels, and Neutral Hostile nothing.
 *
 * A process_ test: `make test-wc3-map-launch` runs it in its own process (see test_map_launch.c).
 */
#include "client/client.h"
#include "server/server.h"
#include "shared/test.h"
#include "common/mapinfo.h"

bool G_TestLaunchedName(uint32_t number, char *name, size_t size);

static void expect_launched_name(uint32_t number, cstring_t expected) {
    char name[64] = "";

    T_ASSERT(G_TestLaunchedName(number, name, sizeof(name)));
    T_STREQ(name, expected);
}

TEST(process_map_launch, names_of_empty_slots_are_player_and_their_number) {
    cstring_t map = "Maps/Launch-lobby.w3m";

    T_ASSERT(SV_StartLocalLobby(map));
    Cmd_ExecuteString("lobby_config 2 4 Launch");
    Cmd_ExecuteString("lobby_slot 0 1 0 1 1 0 0 1 100 \"Host\"");
    Cmd_ExecuteString("lobby_slot 1 1 1 2 2 0 1 1 100 \"Computer (Normal)\"");
    Cmd_ExecuteString("lobby_slot 2 1 2 3 0 0 2 1 100 \"Closed\"");
    Cmd_ExecuteString("lobby_slot 3 1 3 0 0 0 3 1 100 \"Open\"");
    SV_Map(map);

    T_EQ(sv.state, ss_game);
    expect_launched_name(1, "Computer (Normal)");
    expect_launched_name(2, "Fixture Player 3"); /* the fixture's GlobalStrings PLAYER, not retail's "Player" */
    expect_launched_name(3, "Fixture Player 4");
    expect_launched_name(PLAYER_NEUTRAL_AGGRESSIVE, "Fixture Player 25");
}
