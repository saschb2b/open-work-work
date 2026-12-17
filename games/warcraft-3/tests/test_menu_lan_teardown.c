/* test_menu_lan_teardown.c — leaving a hosted LAN lobby tears it down on every route and never probes the dying
 * local server before disconnect runs (issue #2780). */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

static char mlt_commands[4096];
static char mlt_online_mode[8];
static char mlt_connect[64];
static uint32_t mlt_refreshes;

static void mlt_exec(cstring_t text) {
    if (text) strlcat(mlt_commands, text, sizeof(mlt_commands));
}
static cstring_t mlt_cvar_string(cstring_t name, cstring_t fallback) {
    if (!strcmp(name, "online_mode")) return mlt_online_mode[0] ? mlt_online_mode : fallback;
    if (!strcmp(name, "connect")) return mlt_connect;
    if (!strcmp(name, "name")) return "Host";
    return fallback;
}
static void mlt_cvar_set(cstring_t name, cstring_t value) {
    if (!strcmp(name, "online_mode")) snprintf(mlt_online_mode, sizeof(mlt_online_mode), "%s", value ? value : "");
    if (!strcmp(name, "connect")) snprintf(mlt_connect, sizeof(mlt_connect), "%s", value ? value : "");
}
static void mlt_refresh(void) { mlt_refreshes++; }
static uint32_t mlt_count(void) { return 0; }
static bool mlt_server(uint32_t index, menuLanGame_t *out) { (void)index; (void)out; return false; }
static bool mlt_online_true(void) { return true; }
static void mlt_online_void(void) {}
static cstring_t mlt_online_status(void) { return ""; }

static void mlt_enter_hosted_lobby(void) {
    test_glue_setup();
    mlt_commands[0] = '\0';
    snprintf(mlt_online_mode, sizeof(mlt_online_mode), "0");
    mlt_connect[0] = '\0';
    mlt_refreshes = 0;
    mi.Cmd_ExecuteText = mlt_exec;
    mi.Cvar_String = mlt_cvar_string;
    mi.Cvar_Set = mlt_cvar_set;
    mi.LAN_RefreshServers = mlt_refresh;
    mi.LAN_NumServers = mlt_count;
    mi.LAN_Server = mlt_server;
    mi.Online_Begin = mlt_online_true;
    mi.Online_Ready = mlt_online_true;
    mi.Online_Leave = mlt_online_void;
    mi.Online_Status = mlt_online_status;
    Cmd_ExecuteString("menu_host_lobby");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    T_ASSERT(GameSetup_IsLanLobby());
    mlt_commands[0] = '\0';
    mlt_refreshes = 0;
}

TEST(menu_lan_teardown, leaving_lan_lobby_to_online_or_skirmish_disconnects) {
    menuImport_t saved = mi;

    mlt_enter_hosted_lobby();
    Cmd_ExecuteString("menu_online");
    T_NOT_NULL(strstr(mlt_commands, "disconnect\n"));
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_ingame");

    mlt_enter_hosted_lobby();
    Cmd_ExecuteString("menu_single_player_skirmish");
    T_NOT_NULL(strstr(mlt_commands, "disconnect\n"));
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_ingame");

    mi = saved;
}

TEST(menu_lan_teardown, leaving_lan_lobby_to_browser_waits_for_screen_before_probing) {
    menuImport_t saved = mi;

    /* menu_host_lobby sets lan.mode to LAN_MODE_BROWSER before entering gameSetupScreen. */
    mlt_enter_hosted_lobby();
    Cmd_ExecuteString("menu_multiplayer");
    T_NOT_NULL(strstr(mlt_commands, "disconnect\n"));
    /* Disconnect is still queued in Cbuf: must not probe while the host's own server is still active. */
    T_EQ(mlt_refreshes, 0u);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &lanJoinScreen);
    T_EQ(mlt_refreshes, 1u);

    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
