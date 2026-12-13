/* test_server_lan_count.c — the LAN info reply counts the lobby's Open rows ("open"), from which the browser's game
 * module writes 1.29.2's "(1/2)" after a game's name (issue #730; test_menu_lan_count.c): a computer, a closed row and
 * a player who took a row are not open, nor is a row the lobby does not show. */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "server/server.h"

/* Whether the reply holds the \key\value pair `pair` whole (the next character ends the text or starts a key). */
static bool slc_has(cstring_t text, cstring_t pair) {
    cstring_t const at = strstr(text, pair);
    return at && (!at[strlen(pair)] || at[strlen(pair)] == '\\');
}

TEST(server_lan_count, the_lan_reply_counts_the_open_rows) {
    char text[512];

    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    sv.state = ss_lobby;
    svs.lobby.active = true, svs.lobby.slot_count = 4, svs.lobby.game_speed = 2;
    snprintf(svs.lobby.map_path, sizeof(svs.lobby.map_path), "Maps\\(4)LostTemple.w3m");
    FOR_LOOP(i, 4) svs.lobby.slots[i] = (lobbySlot_t){ .visible = true, .type = LOBBY_SLOT_OPEN, .client = MAX_CLIENTS };
    svs.lobby.slots[0] = (lobbySlot_t){ .visible = true, .occupied = true, .type = LOBBY_SLOT_HUMAN, .client = 0 };
    SV_LanInfoText(text, sizeof(text));
    T_ASSERT(slc_has(text, "\\open\\3"));
    svs.lobby.slots[1].type = LOBBY_SLOT_COMPUTER, svs.lobby.slots[2].type = LOBBY_SLOT_CLOSED;
    svs.lobby.slots[3].visible = false;
    SV_LanInfoText(text, sizeof(text));
    T_ASSERT(slc_has(text, "\\open\\0"));
}
