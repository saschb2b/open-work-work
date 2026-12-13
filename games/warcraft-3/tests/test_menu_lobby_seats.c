/* test_menu_lobby_seats.c — the team popup under a map's custom forces (issues #634, #1204). Retail 1.29.2 (WarChasers)
 * lists the forces; picking one moves the player to an open slot of that force, and a force with no open slot is
 * refused. The host publishes such slots with LOBBY_PICK_SEAT; a popup row asks the server for a seat in its force
 * (lobby_seat), the host's own as client 0, since a move changes two slots and the client's seat.
 * test_server_lobby_seats.c and test_server_lobby_seat_cycle.c are the server's side. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
extern char captured_command[8192];

#define MLS_MAP "Maps\\SlotList-forces.w3m" // Defenders: two User slots; Spawns: two Computer slots
#define MLS_PICKS (LOBBY_PICK_RACE | LOBBY_PICK_TEAM | LOBBY_PICK_COLOR | LOBBY_PICK_HANDICAP | \
                   LOBBY_PICK_SEAT) // a slot under a force's name on a map without fixed settings

static cstring_t (*mls_cvar)(cstring_t name, cstring_t fallback);
static char mls_sent[256];

static cstring_t mls_guest_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "connect") ? "192.0.2.1" : mls_cvar(name, fallback);
}
static void mls_server_command(cstring_t text) { snprintf(mls_sent, sizeof(mls_sent), "%s", text); }
static bool mls_disabled(uint32_t slot) {
    char row[32];
    frameDef_t const *frame;
    snprintf(row, sizeof(row), "CreateGamePlayerSlot%u", (unsigned)slot);
    frame = UI_FindChildFrame(UI_FindFrame(row), "TeamButton");
    T_NOT_NULL(frame);
    return !frame || frame->disabled;
}
static cstring_t mls_click(cstring_t command) {
    mls_sent[0] = '\0';
    Cmd_ExecuteString(command);
    return mls_sent;
}

/* The host's lobby on the forces map: every slot may move between the two forces, and the host's popup asks the
 * server for each move, its own force's too; the server refuses a full force. A computer's button stays disabled. */
TEST(menu_lobby_seats, the_host_asks_for_a_slot_of_the_force_it_picks) {
    menuImport_t saved = mi;

    test_glue_setup();
    mi.ServerCommand = mls_server_command;
    Cmd_ExecuteString("menu_host_lobby");
    test_glue_tick(667);
    test_glue_tick(1000);
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_map \"" MLS_MAP "\"");
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    T_NOT_NULL(strstr(captured_command, "lobby_picks 2 0x2f 0x2f 0x2f 0x2f\n"));
    T_ASSERT(!mls_disabled(0));
    T_ASSERT(mls_disabled(2) && mls_disabled(3)); /* the computers' */
    captured_command[0] = '\0';
    T_STREQ(mls_click("menu_game_setup_slot_team 0 0"), "lobby_seat 0\n"); /* the own force: its next open slot */
    T_STREQ(captured_command, ""); /* the host's screen changes nothing itself */
    Cmd_ExecuteString("menu_game_setup_slot_type 3 0"); /* the second computer's slot opens */
    T_STREQ(mls_click("menu_game_setup_slot_team 0 1"), "lobby_seat 1\n");
    T_STREQ(mls_click("menu_game_setup_slot_team 2 0"), ""); /* a computer has nobody to move */
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* A guest's popup asks for a seat in the force it picks, its own included; a team the lobby lacks, the observers
 * without an observer pick and another player's row ask nothing, and a race pick never moves. */
TEST(menu_lobby_seats, a_guest_asks_for_a_slot_of_the_force_it_picks) {
    menuImport_t saved = mi;
    lobbyState_t state = { .active = true, .map_path = MLS_MAP, .slot_count = 4, .teams = 2, .local_slot = 1,
        .slots = {
            { .visible = true, .occupied = true, .client = 0, .map_player = 0, .type = LOBBY_SLOT_HUMAN,
              .handicap = 100, .picks = MLS_PICKS, .name = "Host" },
            { .visible = true, .occupied = true, .client = 1, .map_player = 1, .type = LOBBY_SLOT_HUMAN,
              .race = kPlayerRaceOrc, .color = 1, .handicap = 90, .picks = MLS_PICKS, .name = "Guest" },
            { .visible = true, .client = MAX_CLIENTS, .map_player = 2, .type = LOBBY_SLOT_COMPUTER, .team = 1,
              .color = 2, .difficulty = 1, .handicap = 100, .picks = MLS_PICKS, .name = "Computer (Normal)" },
            { .visible = true, .client = MAX_CLIENTS, .map_player = 3, .type = LOBBY_SLOT_OPEN, .team = 1,
              .color = 3, .difficulty = 1, .handicap = 100, .picks = MLS_PICKS, .name = "Open" },
        } };
    menuExport_t api;

    test_glue_setup();
    mls_cvar = mi.Cvar_String, mi.Cvar_String = mls_guest_cvar, mi.ServerCommand = mls_server_command;
    Cmd_ExecuteString("menu_main");
    test_glue_tick(667);
    test_glue_tick(1000);
    api = M_GetAPI(mi);
    api.UpdateLobbySetup(&state);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    T_ASSERT(!mls_disabled(1) && mls_disabled(0));
    T_STREQ(mls_click("menu_game_setup_slot_team 1 1"), "lobby_seat 1\n");
    T_STREQ(mls_click("menu_game_setup_slot_team 1 0"), "lobby_seat 0\n");
    T_STREQ(mls_click("menu_game_setup_slot_team 1 2"), ""); /* two forces */
    T_STREQ(mls_click("menu_game_setup_slot_team 1 255"), ""); /* no observers in this lobby */
    T_STREQ(mls_click("menu_game_setup_slot_team 0 1"), ""); /* the host's row */
    T_STREQ(mls_click("menu_game_setup_slot_race 1 3"), "lobby_pick 3 0 1 90\n");
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
