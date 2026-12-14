/* test_menu_lobby_picks.c — the lobby screen's slot popups as 1.29.2's LAN lobby enables them (issue #572): each
 * player its own race, team, colour and handicap where the map leaves them open, the host also every computer's and
 * the name popup of every other slot. A guest's pick goes to the server as lobby_pick and shows when the server's
 * echo comes back; the host publishes what each slot's player may change (lobby_picks). The server's side is
 * test_server_lobby_picks.c. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
extern char captured_command[8192];

#define MLP_ALL (LOBBY_PICK_RACE | LOBBY_PICK_TEAM | LOBBY_PICK_COLOR | LOBBY_PICK_HANDICAP) // every pick bit

static cstring_t (*mlp_cvar)(cstring_t name, cstring_t fallback);
static char mlp_sent[256];

/* A guest: the connect target is set, as the LAN browser sets it. */
static cstring_t mlp_guest_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "connect") ? "192.0.2.1" : mlp_cvar(name, fallback);
}
static void mlp_server_command(cstring_t text) { snprintf(mlp_sent, sizeof(mlp_sent), "%s", text); }

static bool mlp_disabled(uint32_t slot, cstring_t child) {
    char row[32];
    frameDef_t const *frame;

    snprintf(row, sizeof(row), "CreateGamePlayerSlot%u", (unsigned)slot);
    frame = UI_FindChildFrame(UI_FindFrame(row), child);
    T_NOT_NULL(frame);
    return !frame || frame->disabled;
}

/* Runs a slot command as a click would and answers what the guest sent the server ("" for nothing). */
static cstring_t mlp_click(cstring_t command) {
    mlp_sent[0] = '\0';
    Cmd_ExecuteString(command);
    return mlp_sent;
}

static lobbyState_t mlp_state(uint32_t local_slot) {
    return (lobbyState_t){ .active = true, .map_path = "Maps\\Transport.w3m", .slot_count = 2, .teams = 2,
        .local_slot = local_slot,
        .slots = {
            { .visible = true, .occupied = true, .client = 0, .map_player = 0, .type = LOBBY_SLOT_HUMAN,
              .race = kPlayerRaceHuman, .handicap = 100, .picks = MLP_ALL, .name = "Host" },
            { .visible = true, .occupied = true, .client = 1, .map_player = 1, .type = LOBBY_SLOT_HUMAN,
              .race = kPlayerRaceHuman, .color = 1, .handicap = 100, .picks = MLP_ALL, .name = "Guest" },
        } };
}

TEST(menu_lobby_picks, a_guest_picks_for_its_own_slot_through_the_server) {
    menuImport_t saved = mi;
    lobbyState_t state = mlp_state(1);
    menuExport_t api;

    test_glue_setup();
    mlp_cvar = mi.Cvar_String, mi.Cvar_String = mlp_guest_cvar, mi.ServerCommand = mlp_server_command;
    Cmd_ExecuteString("menu_main"); /* a guest follows the lobby from any screen */
    test_glue_tick(667);
    test_glue_tick(1000);
    api = M_GetAPI(mi);
    api.UpdateLobbySetup(&state);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    /* Its own row: every choice, and the plain name field; the host's row: nothing. */
    T_ASSERT(!mlp_disabled(1, "RaceMenu") && !mlp_disabled(1, "TeamButton"));
    T_ASSERT(!mlp_disabled(1, "ColorButton") && !mlp_disabled(1, "HandicapMenu"));
    T_ASSERT(mlp_disabled(1, "NameMenu"));
    T_ASSERT(mlp_disabled(0, "RaceMenu") && mlp_disabled(0, "TeamButton") && mlp_disabled(0, "ColorButton"));
    T_ASSERT(mlp_disabled(0, "HandicapMenu") && mlp_disabled(0, "NameMenu"));

    /* Each pick is a request with the slot's other choices as they are; the screen waits for the echo. */
    T_STREQ(mlp_click("menu_game_setup_slot_race 1 2"), "lobby_pick 2 0 1 100\n");
    T_STREQ(mlp_click("menu_game_setup_slot_team 1 1"), "lobby_pick 1 1 1 100\n");
    /* The host holds colour 0 and colour 2 is free: the colour steps to 2, then past the host's to 3. */
    T_STREQ(mlp_click("menu_game_setup_slot_color_next 1"), "lobby_pick 1 0 2 100\n");
    state.slots[0].color = 2;
    api.UpdateLobbySetup(&state);
    T_STREQ(mlp_click("menu_game_setup_slot_color_next 1"), "lobby_pick 1 0 3 100\n");
    /* The echo of an accepted pick redraws the slot; the popup lists the host's teams only. */
    state.slots[1].team = 1;
    api.UpdateLobbySetup(&state);
    T_STREQ(mlp_click("menu_game_setup_slot_team 1 0"), "lobby_pick 1 0 1 100\n");
    T_STREQ(mlp_click("menu_game_setup_slot_team 1 1"), ""); /* its own team again: nothing to change */
    T_STREQ(mlp_click("menu_game_setup_slot_team 1 2"), ""); /* the host has two teams */
    /* Another player's slot is not this guest's to change. */
    T_STREQ(mlp_click("menu_game_setup_slot_race 0 2"), "");
    T_STREQ(mlp_click("menu_game_setup_slot_color_next 0"), "");

    /* Fixed Player Settings: the server leaves only the handicap open. */
    state.slots[1].picks = LOBBY_PICK_HANDICAP;
    api.UpdateLobbySetup(&state);
    T_ASSERT(mlp_disabled(1, "RaceMenu") && mlp_disabled(1, "TeamButton") && mlp_disabled(1, "ColorButton"));
    T_ASSERT(!mlp_disabled(1, "HandicapMenu"));
    T_STREQ(mlp_click("menu_game_setup_slot_race 1 2"), "");
    T_STREQ(mlp_click("menu_game_setup_slot_team 1 0"), "");

    /* Start locks everything but the race, which the countdown locks later. */
    state.slots[1].picks = MLP_ALL, state.starting = true;
    api.UpdateLobbySetup(&state);
    T_ASSERT(mlp_disabled(1, "TeamButton") && mlp_disabled(1, "ColorButton") && mlp_disabled(1, "HandicapMenu"));
    T_ASSERT(!mlp_disabled(1, "RaceMenu"));
    T_STREQ(mlp_click("menu_game_setup_slot_team 1 0"), "");
    T_STREQ(mlp_click("menu_game_setup_slot_race 1 3"), "lobby_pick 3 1 1 100\n");
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

TEST(menu_lobby_picks, the_host_leaves_a_guests_choices_to_the_guest_and_publishes_them) {
    menuImport_t saved = mi;
    lobbyState_t state = mlp_state(0);
    menuExport_t api;

    test_glue_setup();
    mi.ServerCommand = mlp_server_command, mlp_sent[0] = '\0';
    Cmd_ExecuteString("menu_host_lobby");
    api = M_GetAPI(mi);
    api.UpdateLobbySetup(&state);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    /* The guest's row: only the name popup (open, close, kick); the host's own row: its choices. */
    T_ASSERT(!mlp_disabled(1, "NameMenu"));
    T_ASSERT(mlp_disabled(1, "RaceMenu") && mlp_disabled(1, "ColorButton") && mlp_disabled(1, "HandicapMenu"));
    T_ASSERT(!mlp_disabled(0, "RaceMenu") && !mlp_disabled(0, "ColorButton") && !mlp_disabled(0, "HandicapMenu"));
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_slot_race 1 2");
    Cmd_ExecuteString("menu_game_setup_slot_color_next 1");
    T_STREQ(captured_command, "");
    /* The host's own colour steps past the guest's. */
    Cmd_ExecuteString("menu_game_setup_slot_color_next 0");
    T_NOT_NULL(strstr(captured_command, "lobby_slot 0 1 0 1 1 0 2 "));

    /* What each slot's player may change, from the map: Transport.w3m's one force is the only team, which a player
     * may move within (issue #634); FixedSettings.w3m leaves that, the handicap, and the race of its race-selectable
     * first player. */
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_map \"Maps\\Transport.w3m\"");
    T_NOT_NULL(strstr(captured_command, "lobby_picks 1 0x2f 0x2f\n"));
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_map \"Maps\\FixedSettings.w3m\"");
    T_NOT_NULL(strstr(captured_command, "lobby_picks 1 0x2b 0x2a\n"));
    T_STREQ(mlp_sent, "");
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
