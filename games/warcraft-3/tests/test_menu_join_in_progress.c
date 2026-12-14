/* test_menu_join_in_progress.c — the host's Join In Progress and the LAN row of a game one can join to watch (issue
 * #557, beyond 1.29.2). Open Work Work's own checkbox sits under the Observers popup on the LAN create screen, greyed
 * and off unless the popup says Full Observers, and the lobby publishes WC3_MAP_OBSERVERS_JOIN with the other options;
 * a running game that takes a late observer reads "(in progress - observe)" in the LAN list. The game's side is
 * game/tests/t_observer_join.c, the server's test_server_observer_join.c. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "common/game_options.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
extern char captured_command[8192];

static frameDef_t *mjip_pane(cstring_t name) { return UI_FindChildFrame(UI_FindFrame("AdvancedOptionsPane"), name); }

static int mjip_map_list(cstring_t path, cstring_t ext, string_t out, int size) {
    (void)path;
    if (strcmp(ext, ".w3m")) return 0;
    snprintf(out, size, "%s", "Maps\\Transport.w3m");
    return 1;
}

static void mjip_open_lan_create(void) {
    char result[256];
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    T_ASSERT(UI_ClickFrame("MapInfoButton", 1, result, sizeof(result)));
    Cmd_ExecuteString("menu_lan_advanced 1");
    test_glue_tick(0);
}

/* The checkbox is the Random Hero row's copy under the Observers popup, Visibility one row lower; it takes clicks only
 * under Full Observers, and the options word has its bit only there. */
TEST(menu_join_in_progress, the_checkbox_follows_full_observers_and_the_lobby_publishes_it) {
    menuImport_t saved = mi;
    frameDef_t *box, *label;
    char result[256];

    test_glue_setup();
    mi.FS_GetFileList = mjip_map_list;
    mjip_open_lan_create();
    box = mjip_pane("JoinInProgressCheckBox"), label = mjip_pane("JoinInProgressLabel");
    T_NOT_NULL(box); T_NOT_NULL(label);
    if (!box || !label) { mi = saved; return; }
    T_STREQ(label->Text, "Join In Progress:");
    T_ASSERT(box->disabled && !box->CheckBox.Checked); /* No Observers, the default */
    Cmd_ExecuteString("menu_advanced_observers 2"); /* Referees */
    T_ASSERT(box->disabled);
    Cmd_ExecuteString("menu_advanced_observers 0"); /* Full Observers */
    T_ASSERT(!box->disabled);
    test_glue_tick(0);
    captured_command[0] = '\0';
    T_ASSERT(UI_ClickFrame("JoinInProgressCheckBox", 1, result, sizeof(result)));
    T_STREQ(captured_command, "menu_advanced_check 5");
    Cmd_ExecuteString(captured_command);
    T_ASSERT(box->CheckBox.Checked);
    T_EQ(AdvancedOptions_Bits() & WC3_MAP_OBSERVERS_JOIN, WC3_MAP_OBSERVERS_JOIN);
    Cmd_ExecuteString("menu_advanced_observers 1"); /* Observers on Defeat: no observer rows, nobody joins late */
    T_ASSERT(box->disabled);
    T_EQ(AdvancedOptions_Bits() & WC3_MAP_OBSERVERS_JOIN, 0);
    Cmd_ExecuteString("menu_advanced_observers 0");
    test_glue_tick(0);
    T_ASSERT(UI_ClickFrame("JoinInProgressCheckBox", 1, result, sizeof(result)));
    Cmd_ExecuteString(captured_command);
    T_ASSERT(!box->CheckBox.Checked);
    Cmd_ExecuteString("menu_advanced_observers 3"); /* back to No Observers for the suite's later tests */
    T_EQ(AdvancedOptions_Bits(), WC3_GAME_OPTIONS_DEFAULT);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

#define MJIP_GAMES 2 // a running game to watch and a lobby

static bool mjip_server(uint32_t index, menuLanGame_t *out) {
    if (index >= MJIP_GAMES) return false;
    *out = (menuLanGame_t){ .host = "hosty", .mapname = "Maps\\SlotList-plain.w3m", .maxPlayers = 2, .slots = 2 };
    if (!index) out->observe = true, snprintf(out->game, sizeof(out->game), "%s", "00000000000000ee");
    snprintf(out->address, sizeof(out->address), "192.0.2.%u:6112", (unsigned)index + 1);
    return true;
}
static uint32_t mjip_count(void) { return MJIP_GAMES; }
static void mjip_refresh(void) {}

TEST(menu_join_in_progress, the_lan_list_names_a_game_to_watch) {
    menuImport_t saved = mi;
    frameDef_t *box;
    uiMapListState_t const *list;

    test_glue_setup();
    mi.LAN_RefreshServers = mjip_refresh, mi.LAN_NumServers = mjip_count, mi.LAN_Server = mjip_server;
    Cmd_ExecuteString("menu_joinserver");
    test_glue_tick(667);
    test_glue_tick(1000);
    box = UI_FindChildFrame(UI_FindChildFrame(UI_FindFrame("LocalMultiplayerJoin"), "GameListContainer"), "MapListBox");
    list = box ? box->MapListControl.State : NULL;
    T_NOT_NULL(list);
    if (list) {
        T_EQ(list->count, MJIP_GAMES);
        T_NOT_NULL(strstr(list->items[0].name, " (in progress - observe)"));
        T_ASSERT(!strstr(list->items[1].name, "in progress"));
    }
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
