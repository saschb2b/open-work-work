/* test_menu_lobby_join.c — the colour a computer gets when the host seats one (issue #635). Retail 1.29.2 (Adrenaline,
 * measured for #572): after the guest left blue for teal, a computer added in the fourth slot got the freed blue and
 * that slot's Team 4. The server does the same for a joining guest (test_server_lobby_join.c). */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
extern char captured_command[8192];

#define MLJ_PICKS (LOBBY_PICK_RACE | LOBBY_PICK_TEAM | LOBBY_PICK_COLOR | LOBBY_PICK_HANDICAP) // a free map's slot

/* The numbers of the last `lobby_slot <slot>` line the host published: visible, map player, type, race, team, colour,
 * difficulty and handicap; false when there is none. */
static bool mlj_slot(uint32_t slot, unsigned v[8]) {
    char head[24];
    cstring_t line = NULL;
    snprintf(head, sizeof(head), "lobby_slot %u ", (unsigned)slot);
    for (cstring_t p = captured_command; (p = strstr(p, head)); p++) line = p;
    return line && sscanf(line + strlen(head), "%u %u %u %u %u %u %u %u", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5],
                          &v[6], &v[7]) == 8;
}

TEST(menu_lobby_join, a_computer_takes_the_first_colour_nobody_plays) {
    menuImport_t saved = mi;
    lobbyState_t state = { .active = true, .map_path = "Maps\\SlotList-plain.w3m", .slot_count = 4, .teams = 4,
        .local_slot = 0,
        .slots = {
            { .visible = true, .occupied = true, .client = 0, .map_player = 0, .type = LOBBY_SLOT_HUMAN,
              .race = kPlayerRaceHuman, .handicap = 100, .picks = MLJ_PICKS, .name = "Host" },
            { .visible = true, .occupied = true, .client = 1, .map_player = 1, .type = LOBBY_SLOT_HUMAN,
              .race = kPlayerRaceOrc, .team = 0, .color = 2, .handicap = 100, .picks = MLJ_PICKS, .name = "Guest" },
            { .visible = true, .client = MAX_CLIENTS, .map_player = 2, .type = LOBBY_SLOT_CLOSED, .team = 2,
              .color = 2, .difficulty = 1, .handicap = 100, .picks = MLJ_PICKS, .name = "Closed" },
            { .visible = true, .client = MAX_CLIENTS, .map_player = 3, .type = LOBBY_SLOT_OPEN, .team = 3,
              .color = 3, .difficulty = 1, .handicap = 100, .picks = MLJ_PICKS, .name = "Open" },
        } };
    unsigned v[8];
    menuExport_t api;

    test_glue_setup();
    Cmd_ExecuteString("menu_host_lobby");
    api = M_GetAPI(mi);
    api.UpdateLobbySetup(&state);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_slot_type 3 3"); /* Computer (Normal) */
    T_ASSERT(mlj_slot(3, v));
    T_EQ(v[2], 2u); /* a computer */
    T_EQ(v[4], 3u); /* the slot's Team 4 */
    T_EQ(v[5], 1u); /* blue: red is the host's, teal the guest's */
    /* A computer that changes its AI level keeps its colour. */
    Cmd_ExecuteString("menu_game_setup_slot_type 3 4");
    T_ASSERT(mlj_slot(3, v) && v[5] == 1u);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* Issue #2817: the host cannot overwrite its own slot or change any slot type during countdown, while guest slots can
 * be overwritten to Computer/Open/Closed. */
TEST(menu_lobby_kick, host_slot_and_countdown_protect_against_slot_type_overwrite) {
    menuImport_t saved = mi;
    lobbyState_t state = { .active = true, .map_path = "Maps\\SlotList-plain.w3m", .slot_count = 3, .teams = 3,
        .local_slot = 0,
        .slots = {
            { .visible = true, .occupied = true, .client = 0, .map_player = 0, .type = LOBBY_SLOT_HUMAN,
              .race = kPlayerRaceHuman, .handicap = 100, .picks = MLJ_PICKS, .name = "Host" },
            { .visible = true, .occupied = true, .client = 1, .map_player = 1, .type = LOBBY_SLOT_HUMAN,
              .race = kPlayerRaceOrc, .team = 1, .color = 1, .handicap = 100, .picks = MLJ_PICKS, .name = "Guest" },
            { .visible = true, .client = MAX_CLIENTS, .map_player = 2, .type = LOBBY_SLOT_OPEN, .team = 2,
              .color = 2, .difficulty = 1, .handicap = 100, .picks = MLJ_PICKS, .name = "Open" },
        } };
    unsigned v[8];
    menuExport_t api;
    frameDef_t *host_name, *guest_name;

    test_glue_setup();
    Cmd_ExecuteString("menu_host_lobby");
    api = M_GetAPI(mi);
    api.UpdateLobbySetup(&state);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    host_name = UI_FindChildFrame(UI_FindFrame("CreateGamePlayerSlot0"), "NameMenu");
    guest_name = UI_FindChildFrame(UI_FindFrame("CreateGamePlayerSlot1"), "NameMenu");
    T_ASSERT(host_name && host_name->disabled);
    T_ASSERT(guest_name && !guest_name->disabled);

    /* Host's own slot rejects Open, Closed and Computer commands. */
    FOR_LOOP(row, 3) {
        char cmd[48];
        captured_command[0] = '\0';
        snprintf(cmd, sizeof(cmd), "menu_game_setup_slot_type 0 %u", (unsigned)row);
        Cmd_ExecuteString(cmd);
        T_STREQ(captured_command, "");
        T_STREQ(UI_PopupTitleTextFrame(host_name)->Text, "Host");
    }

    /* Guest slot publishes Computer (Normal) cleanly. */
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_slot_type 1 3");
    T_ASSERT(mlj_slot(1, v));
    T_EQ(v[2], (unsigned)LOBBY_SLOT_COMPUTER);

    /* During start countdown, even an occupied guest slot refuses slot-type changes. */
    state.starting = true, state.countdown = 5;
    api.UpdateLobbySetup(&state);
    T_ASSERT(guest_name->disabled);
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_slot_type 1 1");
    T_STREQ(captured_command, "");
    T_STREQ(UI_PopupTitleTextFrame(guest_name)->Text, "Guest");
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* Local cvar hooks so kicked-guest tests can inspect and mutate "connect" and "online_mode". */
static cstring_t (*mlj_prev_cvar)(cstring_t name, cstring_t fallback);
static char mlj_connect[64];
static char mlj_online[8];

static cstring_t mlj_cvar_string(cstring_t name, cstring_t fallback) {
    if (!strcmp(name, "connect")) return mlj_connect[0] ? mlj_connect : fallback;
    if (!strcmp(name, "online_mode")) return mlj_online[0] ? mlj_online : fallback;
    return mlj_prev_cvar ? mlj_prev_cvar(name, fallback) : fallback;
}

static void mlj_cvar_set(cstring_t name, cstring_t value) {
    if (!strcmp(name, "connect")) snprintf(mlj_connect, sizeof(mlj_connect), "%s", value ? value : "");
    if (!strcmp(name, "online_mode")) snprintf(mlj_online, sizeof(mlj_online), "%s", value ? value : "");
}

/* A kicked guest (LAN mid-transition or Internet) leaves the lobby cleanly, clears connect, and ignores late setups. */
TEST(menu_lobby_kick, kicked_lan_and_online_guests_leave_lobby_cleanly) {
    menuImport_t saved = mi;
    lobbyState_t state = { .active = true, .map_path = "Maps\\SlotList-plain.w3m", .slot_count = 2, .teams = 2,
        .local_slot = 1,
        .slots = {
            { .visible = true, .occupied = true, .client = 0, .map_player = 0, .type = LOBBY_SLOT_HUMAN,
              .handicap = 100, .picks = MLJ_PICKS, .name = "Host" },
            { .visible = true, .occupied = true, .client = 1, .map_player = 1, .type = LOBBY_SLOT_HUMAN,
              .team = 1, .color = 1, .handicap = 100, .picks = MLJ_PICKS, .name = "Guest" },
        } };
    menuExport_t api;
    frameDef_t *modal, *dialog;

    /* LAN guest kicked before the entry animation finishes: still returns to LAN browser with cleared connect. */
    test_glue_setup();
    mlj_connect[0] = '\0', mlj_online[0] = '\0', mlj_prev_cvar = mi.Cvar_String;
    mi.Cvar_String = mlj_cvar_string, mi.Cvar_Set = mlj_cvar_set;
    api = M_GetAPI(mi);
    Cmd_ExecuteString("menu_multiplayer");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &lanJoinScreen);
    mi.Cvar_Set("connect", "127.0.0.1:27910");
    api.UpdateLobbySetup(&state); /* begins transition into gameSetupScreen */
    Cmd_ExecuteString("menu_disconnected");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &lanJoinScreen);
    T_STREQ(mi.Cvar_String("connect", ""), "");
    modal = UI_FindFrame("LanLobbyClosedModal");
    dialog = UI_FindFrame("DialogWar3");
    T_ASSERT(modal && !modal->hidden && dialog && !dialog->hidden);
    if (dialog) T_ASSERT(strstr(UI_FindChildFrame(dialog, "DialogText")->Text, "removed") != NULL);
    api.UpdateLobbySetup(&state); /* late lobby packet after kick must not pull guest back into lobby */
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &lanJoinScreen);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;

    /* Internet guest kicked from lobby returns to the online browser rather than the main menu. */
    test_glue_setup();
    mlj_connect[0] = '\0', mlj_online[0] = '\0', mlj_prev_cvar = mi.Cvar_String;
    mi.Cvar_String = mlj_cvar_string, mi.Cvar_Set = mlj_cvar_set;
    api = M_GetAPI(mi);
    Cmd_ExecuteString("menu_online");
    test_glue_tick(667);
    test_glue_tick(1000);
    mi.Cvar_Set("connect", "eos:host");
    api.UpdateLobbySetup(&state);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    Cmd_ExecuteString("menu_disconnected");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &onlineBrowserScreen);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
