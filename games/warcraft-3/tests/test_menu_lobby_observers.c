/* test_menu_lobby_observers.c — observer and referee slots in the lobby screen (issue #556), as 1.29.2's LAN lobby
 * shows them: under Full Observers or Referees the slot list grows to 12 rows, the rows past the map's players are for
 * observers only, a player's team button ends with Observer (Referee), and an observer's row reads Observer for its
 * race and team, the eye for its colour and N/A for its handicap. The server's side is test_server_lobby_observers.c,
 * the game's games/warcraft-3/game/tests/t_lobby_observers.c. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "common/game_options.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
extern char captured_command[8192];

#define MLO_MAP "Maps\\SlotList-plain.w3m" // two User slots, no forces: each player picks its team
#define MLO_ROWS 12 // lobby rows under Full Observers, measured in 1.29.2
#define MLO_PLAYER_PICKS (LOBBY_PICK_RACE | LOBBY_PICK_TEAM | LOBBY_PICK_COLOR | LOBBY_PICK_HANDICAP | \
                          LOBBY_PICK_OBSERVE) // a free map's player slot under Full Observers

static cstring_t (*mlo_cvar)(cstring_t name, cstring_t fallback);
static char mlo_sent[256];

static int mlo_map_list(cstring_t path, cstring_t ext, string_t out, int size) {
    (void)path;
    if (strcmp(ext, ".w3m")) return 0;
    snprintf(out, size, "%s", MLO_MAP);
    return 1;
}
static cstring_t mlo_guest_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "connect") ? "192.0.2.1" : mlo_cvar(name, fallback);
}
static void mlo_server_command(cstring_t text) { snprintf(mlo_sent, sizeof(mlo_sent), "%s", text); }

static frameDef_t *mlo_child(uint32_t slot, cstring_t child) {
    char row[32];
    snprintf(row, sizeof(row), "CreateGamePlayerSlot%u", (unsigned)slot);
    return UI_FindChildFrame(UI_FindFrame(row), child);
}
static bool mlo_disabled(uint32_t slot, cstring_t child) { frameDef_t *f = mlo_child(slot, child); return !f || f->disabled; }
static cstring_t mlo_title(uint32_t slot, cstring_t popup) {
    frameDef_t *f = mlo_child(slot, popup), *title = f ? UI_PopupTitleTextFrame(f) : NULL;
    return title ? title->Text : "";
}

/* The numbers of the last `lobby_slot <slot>` line the host published: visible, map player, type, race, team, colour,
 * difficulty and handicap; false when there is none. */
static bool mlo_slot(uint32_t slot, unsigned v[8]) {
    char head[24];
    cstring_t line = NULL;
    snprintf(head, sizeof(head), "lobby_slot %u ", (unsigned)slot);
    for (cstring_t p = captured_command; (p = strstr(p, head)); p++) line = p;
    return line && sscanf(line + strlen(head), "%u %u %u %u %u %u %u %u", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5],
                          &v[6], &v[7]) == 8;
}

/* The LAN create screen with the Observers popup's row `observers`, then the host's lobby on MLO_MAP. */
static void mlo_host(uint32_t observers) {
    char command[64];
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

/* The options live for the process: No Observers again, as every other test expects. */
static void mlo_end(menuImport_t const *saved) {
    if (mlo_cvar) mi.Cvar_String = mlo_cvar, mlo_cvar = NULL; /* the host's screens again */
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_advanced_observers 3");
    Cmd_ExecuteString("menu_ingame");
    mi = *saved;
}

/* Full Observers: two player rows, then ten open observer rows on the map players the map leaves unused, whose players
 * pick nothing; each player may also watch. The host goes Team 1, Team 2, Observer and back, and reads as observers do. */
TEST(menu_lobby_observers, full_observers_add_observer_rows_and_the_observer_team) {
    menuImport_t saved = mi;
    unsigned v[8];
    char *picks;

    test_glue_setup();
    mi.FS_GetFileList = mlo_map_list;
    mlo_host(0); /* Full Observers */
    T_ASSERT(mlo_slot(MLO_ROWS - 1, v) && !mlo_slot(MLO_ROWS, v));
    FOR_LOOP(slot, MLO_ROWS) {
        T_ASSERT(mlo_slot(slot, v));
        if (slot < 2) {
            T_EQ(v[1], slot);
            T_EQ(v[4], slot); /* the plain list's own team */
            continue;
        }
        T_EQ(v[1], slot); /* map players 2-11, which SlotList-plain.w3m does not use */
        T_EQ(v[2], 0u);   /* open */
        T_EQ(v[4], (unsigned)LOBBY_TEAM_OBSERVER);
    }
    T_NOT_NULL(picks = strstr(captured_command, "lobby_picks 2 0x1f 0x1f 0x0 "));
    T_STREQ(mlo_title(5, "RaceMenu"), "Fixture Observer");
    T_STREQ(mlo_title(5, "HandicapMenu"), "Fixture N/A");

    Cmd_ExecuteString("menu_game_setup_slot_team 0 1");
    T_ASSERT(mlo_slot(0, v) && v[4] == 1);
    Cmd_ExecuteString("menu_game_setup_slot_team 0 255");
    T_ASSERT(mlo_slot(0, v) && v[4] == LOBBY_TEAM_OBSERVER);
    T_STREQ(mlo_title(0, "RaceMenu"), "Fixture Observer");
    T_STREQ(mlo_title(0, "HandicapMenu"), "Fixture N/A");
    T_STREQ(mlo_child(0, "TeamButtonTitle")->Text, "Fixture Observer");
    /* An observer keeps only its team button: race, colour and handicap show what it is. */
    T_ASSERT(mlo_disabled(0, "RaceMenu") && mlo_disabled(0, "ColorButton") && mlo_disabled(0, "HandicapMenu"));
    T_ASSERT(!mlo_disabled(0, "TeamButton"));

    /* A computer never watches: its team popup lists the map's teams only, and an observer row takes none. */
    Cmd_ExecuteString("menu_game_setup_slot_type 1 2");
    Cmd_ExecuteString("menu_game_setup_slot_team 1 255");
    T_ASSERT(mlo_slot(1, v) && v[4] == 1);
    Cmd_ExecuteString("menu_game_setup_slot_team 1 0");
    Cmd_ExecuteString("menu_game_setup_slot_team 1 1");
    T_ASSERT(mlo_slot(1, v) && v[4] == 1);
    T_EQ(v[5], 0u); /* seated on the first free colour: the observing host's red (issue #635) */
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_slot_type 5 2");
    T_STREQ(captured_command, "");

    /* The observer holds no colour: the computer steps through all 24 back to the host's 0, and the host back on
     * Team 1 takes the next free colour. */
    FOR_LOOP(step, 24) Cmd_ExecuteString("menu_game_setup_slot_color_next 1");
    T_ASSERT(mlo_slot(1, v) && v[5] == 0);
    Cmd_ExecuteString("menu_game_setup_slot_team 0 0");
    T_ASSERT(mlo_slot(0, v) && v[4] == 0 && v[5] == 1);
    mlo_end(&saved);
}

/* Referees: the same rows, named Referee. Observers on Defeat seats nobody in the lobby: the map's rows only. */
TEST(menu_lobby_observers, referees_name_the_rows_and_observers_on_defeat_adds_none) {
    menuImport_t saved = mi;
    unsigned v[8];

    test_glue_setup();
    mi.FS_GetFileList = mlo_map_list;
    mlo_host(2); /* Referees */
    T_ASSERT(mlo_slot(MLO_ROWS - 1, v));
    T_STREQ(mlo_title(MLO_ROWS - 1, "RaceMenu"), "Fixture Referee");
    mlo_host(1); /* Observers on Defeat */
    T_ASSERT(mlo_slot(1, v) && !mlo_slot(2, v));
    T_NOT_NULL(strstr(captured_command, "lobby_picks 2 0xf 0xf\n"));
    mlo_end(&saved);
}

/* A guest asks the server for the observers' team and back; an observer row's guest picks nothing. */
TEST(menu_lobby_observers, a_guest_watches_through_the_server) {
    menuImport_t saved = mi;
    lobbyState_t state = { .active = true, .map_path = MLO_MAP, .slot_count = 3, .teams = 2, .local_slot = 1,
        .options = WC3_GAME_OPTIONS_DEFAULT | WC3_MAP_OBSERVERS | WC3_MAP_OBSERVERS_ON_DEATH,
        .slots = {
            { .visible = true, .occupied = true, .client = 0, .map_player = 0, .type = LOBBY_SLOT_HUMAN,
              .race = kPlayerRaceHuman, .handicap = 100, .picks = MLO_PLAYER_PICKS, .name = "Host" },
            { .visible = true, .occupied = true, .client = 1, .map_player = 1, .type = LOBBY_SLOT_HUMAN,
              .race = kPlayerRaceHuman, .team = 1, .color = 1, .handicap = 100, .picks = MLO_PLAYER_PICKS,
              .name = "Guest" },
            { .visible = true, .client = MAX_CLIENTS, .map_player = 2, .type = LOBBY_SLOT_OPEN,
              .team = LOBBY_TEAM_OBSERVER, .color = 2, .handicap = 100, .name = "Open" },
        } };
    menuExport_t api;

    test_glue_setup();
    mlo_cvar = mi.Cvar_String, mi.Cvar_String = mlo_guest_cvar, mi.ServerCommand = mlo_server_command;
    Cmd_ExecuteString("menu_main");
    test_glue_tick(667);
    test_glue_tick(1000);
    api = M_GetAPI(mi);
    api.UpdateLobbySetup(&state);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    T_STREQ(mlo_title(2, "RaceMenu"), "Fixture Observer");
    mlo_sent[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_slot_team 1 255");
    T_STREQ(mlo_sent, "lobby_pick 1 255 1 100\n");
    state.slots[1].team = LOBBY_TEAM_OBSERVER;
    api.UpdateLobbySetup(&state);
    T_ASSERT(mlo_disabled(1, "RaceMenu") && mlo_disabled(1, "ColorButton") && !mlo_disabled(1, "TeamButton"));
    Cmd_ExecuteString("menu_game_setup_slot_team 1 0");
    T_STREQ(mlo_sent, "lobby_pick 1 0 1 100\n");

    /* Seated on the observer row, the guest has nothing to pick. */
    state.slots[1].occupied = false, state.slots[1].type = LOBBY_SLOT_OPEN;
    state.slots[2].occupied = true, state.slots[2].client = 1, state.slots[2].type = LOBBY_SLOT_HUMAN;
    state.local_slot = 2;
    api.UpdateLobbySetup(&state);
    T_ASSERT(mlo_disabled(2, "TeamButton") && mlo_disabled(2, "RaceMenu"));
    mlo_sent[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_slot_team 2 0");
    T_STREQ(mlo_sent, "");
    Cmd_ExecuteString("menu_ingame");
    mlo_end(&saved);
}
