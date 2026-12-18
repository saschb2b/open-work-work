/* test_server_lan_host.c — the LAN info reply names the host player (issue #730). 1.29.2's LAN list reads
 * "Local Game (hosty)", GlobalStrings' GAMENAME with the host's name, which the browser's game module formats from
 * the reply's "host" key (test_menu_lan_game_name.c). The host is the server's loopback client; a dedicated server
 * has none and names no one. */
#include <string.h>

#include "test.h"
#include "common/shared.h"
#include "server/server.h"

/* Whether the reply holds the \key\value pair `pair` whole (the next character ends the text or starts a key). */
static bool slh_has(cstring_t text, cstring_t pair) {
    cstring_t const at = strstr(text, pair);
    return at && (!at[strlen(pair)] || at[strlen(pair)] == '\\');
}

/* A two-row lobby on Twin Rivers with client `n` connected as `name`, over loopback when `local`. */
static void slh_client(uint32_t n, cstring_t name, bool local) {
    client_t *cl = &svs.clients[n];
    cl->state = cs_connected, cl->netchan.remote_address.type = local ? NA_LOOPBACK : NA_IP;
    snprintf(cl->name, sizeof(cl->name), "%s", name);
    svs.num_clients = n + 1 > svs.num_clients ? n + 1 : svs.num_clients;
}
static void slh_lobby(void) {
    memset(&sv, 0, sizeof(sv)); memset(&svs, 0, sizeof(svs));
    sv.state = ss_lobby;
    svs.lobby.active = true, svs.lobby.slot_count = 2, svs.lobby.game_speed = 2;
    snprintf(svs.lobby.map_path, sizeof(svs.lobby.map_path), "Maps\\(2)TwinRivers.w3m");
    snprintf(svs.lobby.map_name, sizeof(svs.lobby.map_name), "Twin Rivers");
}

TEST(server_lan_host, the_reply_names_the_host_player) {
    char text[512];

    slh_lobby();
    slh_client(0, "hosty", true);
    slh_client(1, "guesty", false);
    SV_LanInfoText(text, sizeof(text));
    T_ASSERT(slh_has(text, "\\host\\hosty"));
    T_ASSERT(slh_has(text, "\\hostname\\Twin Rivers")); /* the map pane's title, as before */
    sv.state = ss_game, svs.lobby.active = false; /* a running game names its host too */
    SV_LanInfoText(text, sizeof(text));
    T_ASSERT(slh_has(text, "\\host\\hosty"));
}

TEST(server_lan_host, a_dedicated_server_names_no_host) {
    char text[512];

    slh_lobby();
    slh_client(0, "guesty", false);
    SV_LanInfoText(text, sizeof(text));
    T_ASSERT(slh_has(text, "\\host\\"));
    T_ASSERT(!strstr(text, "guesty"));
}

TEST(server_lan_host, a_backslash_in_the_name_cannot_start_a_key) {
    char text[512];

    slh_lobby();
    slh_client(0, "ho\\sty", true);
    SV_LanInfoText(text, sizeof(text));
    T_ASSERT(slh_has(text, "\\host\\ho/sty"));
}

/* A map in a deep folder keeps its whole path, and the keys behind it stay in the reply (issue #2910). The path was cut
 * at 79 characters, so a browser's row named no map. */
TEST(server_lan_host, the_reply_carries_the_whole_map_path) {
    char text[1024], pair[MAX_PATHLEN + 16];

    slh_lobby();
    slh_client(0, "hosty", true);
    memset(svs.lobby.map_path, 'm', sizeof(svs.lobby.map_path) - 1);
    memcpy(svs.lobby.map_path, "Maps/epicwar/", 13);
    memcpy(svs.lobby.map_path + sizeof(svs.lobby.map_path) - 5, ".w3x", 4);
    memset(svs.lobby.map_name, 'n', sizeof(svs.lobby.map_name) - 1);
    svs.lan_session = 0x101;
    SV_LanInfoText(text, sizeof(text));
    snprintf(pair, sizeof(pair), "\\mapname\\%s", svs.lobby.map_path);
    T_ASSERT(slh_has(text, pair));
    T_ASSERT(slh_has(text, "\\host\\hosty"));
    T_ASSERT(slh_has(text, "\\session\\0000000000000101"));
}
