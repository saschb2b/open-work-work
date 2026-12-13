/* test_menu_lobby_start.c — what a network lobby's Start refuses, and the observers' seat on a map's forces (issue
 * #556). Measured in 1.29.2's LAN lobby (2026-12-13): the host alone gets GlobalStrings' NEED_MORE_THAN_ONE, an
 * observing host with one computer NEED_AT_LEAST_TWO, a host and a computer on one team NEED_MORE_TEAMS, each in a
 * box with OK; a single-player Custom Game starts alone. On WarChasers (forces, fixed settings) a player's team popup
 * ends with Observer, which seats it on the first open observer row, and that row's team popup offers the forces. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "common/game_options.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
extern char captured_command[8192];

#define MLT_PLAIN "Maps\\SlotList-plain.w3m"   // two User slots, no forces: each player picks its team
#define MLT_FORCES "Maps\\SlotList-forces.w3m" // Defenders: two User slots; Spawns: two Computer slots
#define MLT_FULL_OBSERVERS 0 // the Observers popup's row for Full Observers
#define MLT_NO_OBSERVERS 3   // the Observers popup's row for No Observers, every other test's

static cstring_t mlt_map;
static char mlt_sent[256];
static cstring_t (*mlt_cvar)(cstring_t name, cstring_t fallback);

static int mlt_map_list(cstring_t path, cstring_t ext, string_t out, int size) {
    (void)path;
    if (strcmp(ext, ".w3m")) return 0;
    snprintf(out, size, "%s", mlt_map);
    return 1;
}
static void mlt_server_command(cstring_t text) { snprintf(mlt_sent, sizeof(mlt_sent), "%s", text); }
static cstring_t mlt_guest_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "connect") ? "192.0.2.1" : mlt_cvar(name, fallback);
}

/* The LAN create screen with the Observers popup's row `observers`, then the host's lobby on `map`. */
static void mlt_host(cstring_t map, uint32_t observers) {
    char command[64];
    mlt_map = map, mi.FS_GetFileList = mlt_map_list, mi.ServerCommand = mlt_server_command;
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_lan_advanced 1");
    test_glue_tick(0);
    snprintf(command, sizeof(command), "menu_advanced_observers %u", (unsigned)observers);
    Cmd_ExecuteString(command);
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_lan_start");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
}

static bool mlt_box(void) { frameDef_t const *modal = UI_FindFrame("GameSetupStartModal"); return modal && !modal->hidden; }

/* Start, and what it said: "" when the lobby counts down, else the box's text. */
static cstring_t mlt_start(void) {
    frameDef_t const *text;
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_start");
    text = UI_FindFrame("DialogText");
    if (strstr(captured_command, "lobby_countdown")) return mlt_box() ? "box and countdown" : "";
    return mlt_box() && text ? text->Text : "neither box nor countdown";
}

/* The options live for the process: No Observers again, as every other test expects. */
static void mlt_end(menuImport_t const *saved) {
    if (mlt_cvar) mi.Cvar_String = mlt_cvar, mlt_cvar = NULL; /* the host's screens again */
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_advanced_observers 3");
    Cmd_ExecuteString("menu_ingame");
    mi = *saved;
}

/* The host alone needs an opponent; with a computer on its own team it needs a second team; OK closes the box, and
 * the computer on the other team starts the count. */
TEST(menu_lobby_start, a_lan_host_needs_an_opponent_on_another_team) {
    menuImport_t saved = mi;
    char result[256];

    test_glue_setup();
    mlt_host(MLT_PLAIN, MLT_NO_OBSERVERS);
    T_STREQ(mlt_start(), "Fixture You must have an opponent");
    test_glue_tick(0); /* draws the box over the lobby, so its OK takes the click */
    T_ASSERT(!UI_ClickFrame("StartGameButton", 1, result, sizeof(result))); /* the box is modal */
    captured_command[0] = '\0';
    T_ASSERT(UI_ClickFrame("DialogButtonOK", 1, result, sizeof(result)));
    T_STREQ(captured_command, "menu_game_setup_start_ok");
    Cmd_ExecuteString(captured_command);
    T_ASSERT(!mlt_box());
    Cmd_ExecuteString("menu_game_setup_slot_type 1 3"); /* Computer (Normal), on its row's team 1 */
    Cmd_ExecuteString("menu_game_setup_slot_team_next 1"); /* the host's team 0 */
    T_STREQ(mlt_start(), "Fixture All players are on the same team");
    Cmd_ExecuteString("menu_game_setup_start_ok");
    Cmd_ExecuteString("menu_game_setup_slot_team_next 1");
    T_STREQ(mlt_start(), "");
    mlt_end(&saved);
}

/* An observing host and one computer leave one player. */
TEST(menu_lobby_start, an_observing_host_needs_two_players) {
    menuImport_t saved = mi;

    test_glue_setup();
    mlt_host(MLT_PLAIN, MLT_FULL_OBSERVERS);
    Cmd_ExecuteString("menu_game_setup_slot_team_next 0");
    Cmd_ExecuteString("menu_game_setup_slot_team_next 0"); /* Team 1, Team 2, Observer */
    Cmd_ExecuteString("menu_game_setup_slot_type 1 3");
    T_STREQ(mlt_start(), "Fixture At least two non-observer players");
    Cmd_ExecuteString("menu_game_setup_start_ok");
    mlt_end(&saved);
}

/* A single-player Custom Game has no such rule: the player alone starts the map. */
TEST(menu_lobby_start, a_custom_game_starts_alone) {
    menuImport_t saved = mi;

    test_glue_setup();
    mlt_map = MLT_PLAIN, mi.FS_GetFileList = mlt_map_list;
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_single_player_skirmish");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_lan_select 0");
    Cmd_ExecuteString("menu_game_setup_slot_type 1 1"); /* Closed */
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_start");
    T_NOT_NULL(strstr(captured_command, "lobby_start_local"));
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* Under Full Observers a forces map's players may watch: the observer rows follow the forces under "Observers:" (1.29.2
 * on WarChasers), with Spawns full the host's team button asks the server for an observer row, and an observer row's
 * player may move back to a force with an open slot. */
TEST(menu_lobby_start, a_forces_map_seats_its_observers_on_the_observer_rows) {
    menuImport_t saved = mi;
    lobbyState_t state = { .active = true, .map_path = MLT_FORCES, .slot_count = 5, .teams = 2, .local_slot = 4,
        .options = WC3_GAME_OPTIONS_DEFAULT | WC3_MAP_OBSERVERS | WC3_MAP_OBSERVERS_ON_DEATH,
        .slots = {
            { .visible = true, .occupied = true, .client = 0, .map_player = 0, .type = LOBBY_SLOT_HUMAN,
              .handicap = 100, .picks = 0x3f, .name = "Host" },
            { .visible = true, .client = MAX_CLIENTS, .map_player = 1, .type = LOBBY_SLOT_OPEN, .color = 1,
              .handicap = 100, .picks = 0x3f, .name = "Open" },
            { .visible = true, .client = MAX_CLIENTS, .map_player = 2, .type = LOBBY_SLOT_COMPUTER, .team = 1,
              .color = 2, .difficulty = 1, .handicap = 100, .picks = 0x3f, .name = "Computer (Normal)" },
            { .visible = true, .client = MAX_CLIENTS, .map_player = 3, .type = LOBBY_SLOT_COMPUTER, .team = 1,
              .color = 3, .difficulty = 1, .handicap = 100, .picks = 0x3f, .name = "Computer (Normal)" },
            { .visible = true, .occupied = true, .client = 1, .map_player = 4, .type = LOBBY_SLOT_HUMAN,
              .team = LOBBY_TEAM_OBSERVER, .color = 4, .handicap = 100, .picks = 0x32, .name = "Guest" },
        } };
    rect_t container, rect;
    frameDef_t const *header;

    test_glue_setup();
    mlt_host(MLT_FORCES, MLT_FULL_OBSERVERS);
    T_NOT_NULL(strstr(captured_command, "lobby_picks 2 0x3f 0x3f 0x3f 0x3f 0x32 "));
    UI_DrawFrame(UI_FindFrame("GameChatroom"));
    T_ASSERT(UI_FrameLaidOutRect(UI_FindFrame("TeamSetupContainer"), &container));
    header = UI_FindFrame("CreateGameForce2");
    T_STREQ(header ? header->Text : "", "Fixture Observers:");
    T_ASSERT(header && UI_FrameLaidOutRect(header, &rect));
    T_FEQ(rect.y, container.y + 6 * 0.025f, 0.0001f); /* Defenders and its two slots, Spawns and its two, Observers: */
    T_ASSERT(UI_FrameLaidOutRect(UI_FindFrame("CreateGamePlayerSlot4"), &rect));
    T_FEQ(rect.y, container.y + 7 * 0.025f, 0.0001f);
    mlt_sent[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_slot_team_next 0"); /* both Spawns slots hold computers */
    T_STREQ(mlt_sent, "lobby_pick 0 255 0 100\n");

    /* A guest on an observer row asks for Defenders, the force with an open slot. */
    mlt_cvar = mi.Cvar_String, mi.Cvar_String = mlt_guest_cvar;
    Cmd_ExecuteString("menu_main");
    test_glue_tick(667);
    test_glue_tick(1000);
    M_GetAPI(mi).UpdateLobbySetup(&state);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    mlt_sent[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_slot_team_next 4");
    T_STREQ(mlt_sent, "lobby_pick 0 0 4 100\n");
    Cmd_ExecuteString("menu_ingame");
    mlt_end(&saved);
}
