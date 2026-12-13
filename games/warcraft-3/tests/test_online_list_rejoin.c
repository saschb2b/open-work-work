/* The Internet list's rejoin row (games/warcraft-3/menu/online_list.c, issue #553): an Internet game in progress
 * that this player can rejoin is known only by its map, so the row names the map's file and says so, as the LAN list
 * does, and Join takes it while its map is here or downloads. */
#include <string.h>

#include "shared/test.h"
#include "games/warcraft-3/menu/online_list.h"

TEST(online_list, a_rejoin_row_names_its_map_in_progress) {
    menuLanGame_t game = { .address = "eos:r", .mapname = "Maps\\Download\\Footmen.w3x", .game = "00000000000000e1",
                           .rejoin = true, .map = MENU_GAME_MAP_MISSING };
    char row[256];

    OnlineList_Row(&game, 0, row, sizeof(row));
    T_NOT_NULL(strstr(row, "-\t"));
    T_NOT_NULL(strstr(row, "Footmen.w3x (in progress - rejoin)"));
    T_NULL(strstr(row, "Maps\\Download"));
    T_ASSERT(OnlineList_Joinable(&game));
    game.map = MENU_GAME_MAP_UNSAFE; /* a path the download would not store: no rejoin from here */
    T_ASSERT(!OnlineList_Joinable(&game));
}
