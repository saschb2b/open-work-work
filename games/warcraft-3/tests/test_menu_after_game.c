/* test_menu_after_game.c — where the score screen's OK leads (issue #844). In 1.29.2 it returns to the screen the game
 * was made on, measured: a single-player custom game's Custom Game screen, a LAN game's Local Area Network screen. The
 * game asks for menu_game_ended; the menu remembers the lobby as a map load suspends it (M_Shutdown). A game made
 * anywhere else (a saved game, a map from the command line) still returns to the main menu. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

static int mag_map_list(cstring_t path, cstring_t ext, string_t out, int size) {
    (void)path;
    if (strcmp(ext, ".w3m")) return 0;
    snprintf(out, size, "%s", "Maps\\Transport.w3m");
    return 1;
}

static cstring_t (*mag_cvar)(cstring_t name, cstring_t fallback);

static cstring_t mag_guest_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "connect") ? "192.0.2.1" : mag_cvar(name, fallback);
}
static void mag_server_command(cstring_t text) { (void)text; }

static void mag_tick(void) { test_glue_tick(667); test_glue_tick(1000); }

/* The game ran and ended: the map load suspended the menu, the return resumed it and ran the game's destination. */
static uiScreen_t *mag_after_game(void) {
    M_Shutdown();
    M_Init();
    Cmd_ExecuteString("menu_game_ended");
    mag_tick();
    return UI_GetCurrentScreen();
}

TEST(menu_after_game, a_custom_game_returns_to_the_custom_game_screen) {
    menuImport_t saved = mi;

    test_glue_setup();
    mi.FS_GetFileList = mag_map_list;
    Cmd_ExecuteString("menu_game");
    mag_tick();
    Cmd_ExecuteString("menu_single_player_skirmish");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_lan_select 0");
    Cmd_ExecuteString("menu_game_setup_start");
    T_NULL(UI_GetCurrentScreen()); /* Start clears the lobby before the map loads */
    T_ASSERT(mag_after_game() == &gameSetupScreen);
    T_ASSERT(GameSetup_IsSkirmish());
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

TEST(menu_after_game, a_lan_game_returns_its_host_and_its_guest_to_the_lan_screen) {
    menuImport_t saved = mi;
    lobbyState_t state = { .active = true, .map_path = "Maps\\Transport.w3m", .slot_count = 2, .teams = 2,
        .local_slot = 1,
        .slots = {
            { .visible = true, .occupied = true, .client = 0, .map_player = 0, .type = LOBBY_SLOT_HUMAN,
              .race = kPlayerRaceHuman, .handicap = 100, .name = "Host" },
            { .visible = true, .occupied = true, .client = 1, .map_player = 1, .type = LOBBY_SLOT_HUMAN,
              .race = kPlayerRaceHuman, .color = 1, .handicap = 100, .name = "Guest" },
        } };

    test_glue_setup();
    Cmd_ExecuteString("menu_host_lobby");
    mag_tick();
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    T_ASSERT(mag_after_game() == &lanJoinScreen);

    mag_cvar = mi.Cvar_String, mi.Cvar_String = mag_guest_cvar, mi.ServerCommand = mag_server_command;
    Cmd_ExecuteString("menu_main");
    mag_tick();
    M_GetAPI(mi).UpdateLobbySetup(&state);
    mag_tick();
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    T_ASSERT(mag_after_game() == &lanJoinScreen);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

TEST(menu_after_game, a_game_made_elsewhere_returns_to_the_main_menu_and_the_lobby_is_used_once) {
    menuImport_t saved = mi;

    test_glue_setup();
    Cmd_ExecuteString("menu_host_lobby");
    mag_tick();
    T_ASSERT(mag_after_game() == &lanJoinScreen);
    Cmd_ExecuteString("menu_ingame"); /* the next game starts from no screen (a map on the command line) and ends */
    M_Shutdown();
    M_Init();
    Cmd_ExecuteString("menu_game_ended");
    mag_tick();
    T_ASSERT(UI_GetCurrentScreen() == &mainMenuScreen);
    Cmd_ExecuteString("menu_single_player_saved_games"); /* a saved game's load */
    mag_tick();
    T_ASSERT(mag_after_game() == &mainMenuScreen);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
