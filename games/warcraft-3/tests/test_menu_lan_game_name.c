/* test_menu_lan_game_name.c — a LAN game is named after its host, as 1.29.2 names it (issue #730, measured on
 * 2026-12-13 with two LAN instances): GlobalStrings' GAMENAME ("Local Game (%s)") with the host player's name, in the
 * LAN list's row and in the lobby's Game Name. The host's name comes with the LAN reply's "host" key
 * (test_server_lan_host.c) and, in the lobby, from the row of client 0, the host's own loopback client. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

#define MGN_MAP "Maps\\SlotList-plain.w3m" // two User slots
#define MGN_GAMES 2 // a host that names itself, then one from before the "host" key

static cstring_t (*mgn_cvar)(cstring_t name, cstring_t fallback);

static bool mgn_server(uint32_t index, menuLanGame_t *out) {
    if (index >= MGN_GAMES) return false;
    *out = (menuLanGame_t){ .hostname = "Twin Rivers", .mapname = "Maps\\Melee\\TwinRivers.w3m", .maxPlayers = 2 };
    snprintf(out->host, sizeof(out->host), "%s", index ? "" : "hosty");
    snprintf(out->address, sizeof(out->address), "192.0.2.%u:6112", (unsigned)index + 1);
    return true;
}
static uint32_t mgn_count(void) { return MGN_GAMES; }
static void mgn_refresh(void) {}
static int mgn_map_list(cstring_t path, cstring_t ext, string_t out, int size) {
    (void)path;
    if (strcmp(ext, ".w3m")) return 0;
    snprintf(out, size, "%s", MGN_MAP);
    return 1;
}
static cstring_t mgn_host_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "name") ? "ahosty" : mgn_cvar(name, fallback);
}
static cstring_t mgn_guest_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "connect") ? "192.0.2.1" : mgn_cvar(name, fallback);
}
static cstring_t mgn_game_name(void) {
    frameDef_t const *f = UI_FindFrame("GameNameValue");
    return f ? f->Text : "";
}

TEST(menu_lan_game_name, the_lan_list_names_a_game_after_its_host) {
    menuImport_t saved = mi;
    uiMapListState_t const *list;
    frameDef_t *box, *root, *creator, *title;

    test_glue_setup();
    mi.LAN_RefreshServers = mgn_refresh, mi.LAN_NumServers = mgn_count, mi.LAN_Server = mgn_server;
    Cmd_ExecuteString("menu_joinserver");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &lanJoinScreen);
    root = UI_FindFrame("LocalMultiplayerJoin");
    box = root ? UI_FindChildFrame(UI_FindChildFrame(root, "GameListContainer"), "MapListBox") : NULL;
    list = box ? box->MapListControl.State : NULL;
    T_NOT_NULL(list);
    if (list) {
        T_EQ(list->count, MGN_GAMES);
        T_STREQ(list->items[0].name, "Fixture Local Game (hosty)");
        T_STREQ(list->items[1].name, "Twin Rivers"); /* a host that does not say its name keeps the game's */
    }
    Cmd_ExecuteString("menu_lan_select 0");
    test_glue_tick(100);
    T_NOT_NULL(creator = UI_FindFrame("GameCreatorValue"));
    if (creator) T_STREQ(creator->Text, "hosty");
    title = root ? UI_FindChildFrame(UI_FindChildFrame(root, "MapInfoPaneContainer"), "MapNameValue") : NULL;
    T_NOT_NULL(title);
    if (title) T_STREQ(title->Text, "Twin Rivers");
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

TEST(menu_lan_game_name, the_hosts_lobby_is_named_after_the_host) {
    menuImport_t saved = mi;

    test_glue_setup();
    mgn_cvar = mi.Cvar_String, mi.Cvar_String = mgn_host_cvar, mi.FS_GetFileList = mgn_map_list;
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_lan_start");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    T_STREQ(mgn_game_name(), "Fixture Local Game (ahosty)"); /* before the server's first svc_lobby_setup */
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

TEST(menu_lan_game_name, a_guests_lobby_is_named_after_the_host) {
    menuImport_t saved = mi;
    lobbyState_t state = { .active = true, .map_path = MGN_MAP, .map_name = "Twin Rivers", .slot_count = 2,
        .teams = 2, .local_slot = 0,
        .slots = {
            { .visible = true, .occupied = true, .client = 1, .map_player = 0, .type = LOBBY_SLOT_HUMAN,
              .handicap = 100, .name = "guesty" },
            { .visible = true, .occupied = true, .client = 0, .map_player = 1, .type = LOBBY_SLOT_HUMAN,
              .team = 1, .color = 1, .handicap = 100, .name = "hosty" },
        } };
    menuExport_t api;

    test_glue_setup();
    mgn_cvar = mi.Cvar_String, mi.Cvar_String = mgn_guest_cvar;
    Cmd_ExecuteString("menu_main");
    test_glue_tick(667);
    test_glue_tick(1000);
    api = M_GetAPI(mi);
    api.UpdateLobbySetup(&state);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    T_STREQ(mgn_game_name(), "Fixture Local Game (hosty)"); /* the host took the second row */
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
