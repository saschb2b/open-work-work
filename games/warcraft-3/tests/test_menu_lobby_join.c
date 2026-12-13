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
