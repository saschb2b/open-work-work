/* The Internet list's observe row (games/warcraft-3/menu/online_list.c, issue #1260): a running game whose host
 * takes a late observer is listed by its room again; the row says so, as the LAN list does, and Join takes it while
 * its map is here or downloads, however many play. */
#include <string.h>

#include "shared/test.h"
#include "games/warcraft-3/menu/online_list.h"

TEST(online_list, an_observe_row_says_its_game_runs_and_joins_when_full) {
    menuLanGame_t game = { .address = "eos:o", .hostname = "Twisted Meadows", .mapname = "Maps\\(2)TwistedMeadows.w3x",
                           .host = "Ann", .game = "0000000000000e0b", .players = 2, .slots = 2, .observe = true,
                           .map = MENU_GAME_MAP_SAME };
    char row[256];

    OnlineList_Row(&game, 0, row, sizeof(row));
    T_NOT_NULL(strstr(row, "Twisted Meadows (in progress - observe)"));
    T_NULL(strstr(row, "|cffff6060")); /* the full room's red count: the 1v1 is full, but a watcher takes no slot */
    T_ASSERT(OnlineList_Joinable(&game));
    game.map = MENU_GAME_MAP_DIFFERENT; /* another version of the map cannot watch it */
    T_ASSERT(!OnlineList_Joinable(&game));
    game.map = MENU_GAME_MAP_SAME, game.observe = false; /* a full lobby stays full */
    T_ASSERT(!OnlineList_Joinable(&game));
}
