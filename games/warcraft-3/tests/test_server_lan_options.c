/* test_server_lan_options.c — the LAN info reply carries the host's game options word (issue #556). 1.29.2's LAN
 * list tags a game whose Observers popup lets people watch: "Local Game (hosty) (13/24) (observers)" under Full
 * Observers, GlobalStrings' GAMELIST_REFEREES under Referees. The server does not read the word; the browser's game
 * module does (test_menu_lan_options.c). */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "server/server.h"

#define SLO_OPTIONS 0x400678u // a lobby's options word: Referees, Lock Teams, Teams Together, Visibility Default

/* Whether the reply holds the \key\value pair `pair` whole (the next character ends the text or starts a key). */
static bool slo_has(cstring_t text, cstring_t pair) {
    cstring_t const at = strstr(text, pair);
    return at && (!at[strlen(pair)] || at[strlen(pair)] == '\\');
}

TEST(server_lan_options, a_lobby_says_its_options_in_the_lan_reply) {
    char text[512], pair[32];

    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    sv.state = ss_lobby;
    svs.lobby.active = true, svs.lobby.slot_count = 4, svs.lobby.options = SLO_OPTIONS, svs.lobby.game_speed = 2;
    snprintf(svs.lobby.map_path, sizeof(svs.lobby.map_path), "Maps\\(4)LostTemple.w3m");
    snprintf(svs.lobby.map_name, sizeof(svs.lobby.map_name), "Lost Temple");
    SV_LanInfoText(text, sizeof(text));
    snprintf(pair, sizeof(pair), "\\options\\%u", (unsigned)SLO_OPTIONS);
    T_ASSERT(slo_has(text, "\\hostname\\Lost Temple"));
    T_ASSERT(slo_has(text, "\\slots\\4"));
    T_ASSERT(slo_has(text, pair));
}
