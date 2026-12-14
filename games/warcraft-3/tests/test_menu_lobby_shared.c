/* test_menu_lobby_shared.c — the co-op campaign's lobby row (issue #558, docs/games/warcraft-3/coop-campaign.md). A
 * network lobby on a map with one User player (a campaign mission's shape) offers a row that shares that player: it
 * is published on the host's map player with LOBBY_TEAM_SHARED, picks nothing, reads "Share Units" (GlobalStrings'
 * SHARE_UNITS, retail's Allies column) for its team and N/A for its handicap, and holds no colour of its own. A
 * single-player game, which nobody joins, and a map with two User players get none. The server's side is
 * test_server_shared_seat.c. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
extern char captured_command[8192];

/* The numbers of the last `lobby_slot <slot>` line: visible, map player, type, race, team, colour, difficulty and
 * handicap; false when there is none. */
static bool mls_slot(uint32_t slot, unsigned v[8]) {
    char head[24];
    cstring_t line = NULL;
    snprintf(head, sizeof(head), "lobby_slot %u ", (unsigned)slot);
    for (cstring_t p = captured_command; (p = strstr(p, head)); p++) line = p;
    return line && sscanf(line + strlen(head), "%u %u %u %u %u %u %u %u", &v[0], &v[1], &v[2], &v[3], &v[4], &v[5],
                          &v[6], &v[7]) == 8;
}

static frameDef_t *mls_child(uint32_t slot, cstring_t child) {
    char row[32];
    snprintf(row, sizeof(row), "CreateGamePlayerSlot%u", (unsigned)slot);
    return UI_FindChildFrame(UI_FindFrame(row), child);
}

/* The LAN host's lobby on `map`. */
static void mls_host(cstring_t map) {
    char command[96];
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    captured_command[0] = '\0';
    snprintf(command, sizeof(command), "menu_game_setup_map \"%s\"", map);
    Cmd_ExecuteString(command);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
}

TEST(menu_lobby_shared, a_one_user_map_offers_a_row_that_shares_the_hosts_player) {
    menuImport_t saved = mi;
    frameDef_t *title;
    unsigned v[8];

    test_glue_setup();
    mls_host("Maps\\SlotList-solo.w3m");
    T_ASSERT(mls_slot(0, v) && v[1] == 0 && v[2] == 1); /* the host's own User row */
    T_ASSERT(mls_slot(1, v) && v[1] == 1 && v[2] == 2); /* the map's computer */
    T_ASSERT(mls_slot(2, v));
    T_EQ(v[0], 1u);
    T_EQ(v[1], 0u); /* the host's map player */
    T_EQ(v[2], 0u); /* open for a guest */
    T_EQ(v[4], (unsigned)LOBBY_TEAM_SHARED);
    T_EQ(v[5], 0u); /* the shared player's colour */
    T_ASSERT(!mls_slot(3, v));
    T_NOT_NULL(strstr(captured_command, "lobby_picks "));
    T_NOT_NULL(strstr(strstr(captured_command, "lobby_picks "), " 0x0\n")); /* the shared row picks nothing */
    title = mls_child(2, "TeamButtonTitle");
    T_ASSERT(title && !strcmp(title->Text, "Fixture Share Units"));
    title = mls_child(2, "HandicapMenu") ? UI_PopupTitleTextFrame(mls_child(2, "HandicapMenu")) : NULL;
    T_ASSERT(title && !strcmp(title->Text, "Fixture N/A"));
    T_ASSERT(mls_child(2, "TeamButton")->disabled && mls_child(2, "RaceMenu")->disabled);

    /* Two User players: every guest gets a player of its own, so no row shares one. */
    mls_host("Maps\\SlotList-plain.w3m");
    T_ASSERT(mls_slot(1, v) && v[4] != LOBBY_TEAM_SHARED);
    T_ASSERT(!mls_slot(2, v));
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* Human01's lobby holds the host's row and the Share Units row alone (its computers are the script's): with the guest
 * on it, two humans play and Start goes on; with the row open the host is alone, as 1.29.2 refuses. */
TEST(menu_lobby_shared, start_counts_the_guest_on_share_units) {
    lobbyStartRow_t rows[2] = { { .taken = true, .team = 0 }, { .taken = true, .team = LOBBY_TEAM_SHARED } };
    T_NULL(GameSetup_StartRefusal(rows, 2, false));
    rows[1].taken = false;
    T_STREQ(GameSetup_StartRefusal(rows, 2, false), "NEED_MORE_THAN_ONE");
}
