/* The Internet list's rejoin row once its host answered (issue #1236): the row shows the game's name and players from
 * the host's "info" answer, as a LAN rejoin row does, and still says the game is in progress. */
#include <string.h>

#include "shared/test.h"
#include "games/warcraft-3/menu/online_list.h"

TEST(online_list, a_rejoin_row_shows_the_hosts_game_name_and_players) {
    menuLanGame_t game = { .address = "eos:r", .mapname = "Maps\\Download\\Footmen.w3x", .game = "00000000000000e1",
                           .hostname = "Footmen Frenzy", .host = "Ann", .players = 3, .slots = 8, .rejoin = true,
                           .map = MENU_GAME_MAP_SAME };
    char row[256];

    OnlineList_Row(&game, 0, row, sizeof(row));
    T_NOT_NULL(strstr(row, "3/8\t"));
    T_NOT_NULL(strstr(row, "Footmen Frenzy (in progress - rejoin)"));
    T_NOT_NULL(strstr(row, "Ann"));
    T_NULL(strstr(row, "Footmen.w3x"));
    game.players = 8; /* a full game still takes its own player back, and its count is not red */
    T_ASSERT(OnlineList_Joinable(&game));
    OnlineList_Row(&game, 0, row, sizeof(row));
    T_NULL(strstr(row, "|cffff6060")); /* online_list.c's red for a room without a free slot */
}
