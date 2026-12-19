/* The Internet game browser's search, filters, sort and row text (games/warcraft-3/menu/online_list.c): what the
 * player sees of the service's games, without the SDK or a screen. */
#include "shared/test.h"
#include "games/warcraft-3/menu/online_list.h"

/* Three rooms as the service lists them: a full melee game, a custom map this player lacks and one in another
 * version. Ages: 30 s, 10 min and 3 h before ONLINE_TEST_NOW. */
#define ONLINE_TEST_NOW 1800000000u // Unix seconds the tests take as now

static menuLanGame_t const online_test_games[] = {
    { .address = "eos:a", .hostname = "Twisted Meadows", .mapname = "Maps\\Melee\\TwistedMeadows.w3x", .host = "Grubby",
      .players = 4, .slots = 4, .created = ONLINE_TEST_NOW - 30, .map = MENU_GAME_MAP_SAME },
    { .address = "eos:b", .hostname = "DotA Allstars (FFA)", .mapname = "Maps\\Download\\DotA v6.61c.w3x", .host = "moon",
      .players = 3, .slots = 10, .created = ONLINE_TEST_NOW - 600, .map = MENU_GAME_MAP_MISSING },
    { .address = "eos:c", .hostname = "Footmen Frenzy", .mapname = "Maps\\Download\\Footmen.w3x", .host = "Ashley",
      .players = 1, .slots = 8, .created = ONLINE_TEST_NOW - 3 * 3600, .map = MENU_GAME_MAP_DIFFERENT },
};
#define ONLINE_TEST_COUNT (sizeof(online_test_games) / sizeof(online_test_games[0])) // rooms above

/* The order the view shows, as a string of the rooms' address letters ("bca"). */
static void online_test_order(onlineListView_t const *view, char *out) {
    uint32_t order[ONLINE_LIST_MAX], shown = OnlineList_Order(view, online_test_games, ONLINE_TEST_COUNT, order);
    FOR_LOOP(i, shown) out[i] = online_test_games[order[i]].address[4];
    out[shown] = '\0';
}

TEST(online_list, search_words_match_game_map_or_host_ignoring_case) {
    onlineListView_t view = {0};
    char order[8];
    snprintf(view.query, sizeof(view.query), "dota ffa");
    online_test_order(&view, order);
    T_STREQ(order, "b"); /* both words in the game's name */
    snprintf(view.query, sizeof(view.query), "GRUBBY");
    online_test_order(&view, order);
    T_STREQ(order, "a"); /* the host */
    snprintf(view.query, sizeof(view.query), "footmen.w3x");
    online_test_order(&view, order);
    T_STREQ(order, "c"); /* the map file */
    snprintf(view.query, sizeof(view.query), "download");
    online_test_order(&view, order);
    T_STREQ(order, ""); /* not its folder */
    snprintf(view.query, sizeof(view.query), "dota grubby");
    online_test_order(&view, order);
    T_STREQ(order, ""); /* every word must match */
    snprintf(view.query, sizeof(view.query), "  ");
    online_test_order(&view, order);
    T_EQ(strlen(order), ONLINE_TEST_COUNT); /* blanks are no search */
}

/* A misspelled game, map or host is found as on the lists of maps on disk (#2911); games whose name has the words
 * come first, then those found by host or map file, then near ones, and the chosen column orders each group. */
TEST(online_list, typos_are_found_below_games_that_have_the_words) {
    menuLanGame_t const games[] = {
        { .address = "eos:n", .hostname = "Footman Wars", .mapname = "Maps\\FW.w3x", .host = "a", .players = 9, .slots = 12 },
        { .address = "eos:h", .hostname = "Melee", .mapname = "Maps\\M.w3x", .host = "Footmen", .players = 8, .slots = 12 },
        { .address = "eos:x", .hostname = "Footmen Frenzy", .mapname = "Maps\\FF.w3x", .host = "b", .players = 1, .slots = 12 },
        { .address = "eos:y", .hostname = "Footmen Vs All", .mapname = "Maps\\FV.w3x", .host = "c", .players = 2, .slots = 12 },
        { .address = "eos:z", .hostname = "Castle Fight", .mapname = "Maps\\CF.w3x", .host = "d", .players = 7, .slots = 12 },
    };
    onlineListView_t view = { .sort = ONLINE_SORT_PLAYERS, .descending = true };
    uint32_t ids[ONLINE_LIST_MAX];
    char order[8];
    snprintf(view.query, sizeof(view.query), "dotta");
    online_test_order(&view, order);
    T_STREQ(order, "b");
    snprintf(view.query, sizeof(view.query), "grubyb"); /* the host */
    online_test_order(&view, order);
    T_STREQ(order, "a");
    snprintf(view.query, sizeof(view.query), "dotta grubby");
    online_test_order(&view, order);
    T_STREQ(order, ""); /* every word must still match */
    snprintf(view.query, sizeof(view.query), "footmen");
    T_EQ(OnlineList_Order(&view, games, 5, ids), 4u);
    T_EQ(ids[0], 3u); T_EQ(ids[1], 2u); /* by name, most players first */
    T_EQ(ids[2], 1u);                   /* by host */
    T_EQ(ids[3], 0u);                   /* a letter off, though most players are in it */
}

TEST(online_list, filters_hide_full_rooms_and_maps_this_player_cannot_use) {
    onlineListView_t view = { .open_only = true };
    char order[8];
    online_test_order(&view, order);
    T_ASSERT(!strchr(order, 'a')); /* 4 of 4 */
    T_EQ(strlen(order), 2u);
    view = (onlineListView_t){ .have_map = true };
    online_test_order(&view, order);
    T_STREQ(order, "a"); /* missing and another version are hidden */
    view.open_only = true;
    online_test_order(&view, order);
    T_STREQ(order, "");
}

TEST(online_list, each_column_sorts_both_ways_with_stable_ties) {
    onlineListView_t view = { .sort = ONLINE_SORT_PLAYERS, .descending = true };
    char order[8];
    online_test_order(&view, order);
    T_STREQ(order, "abc");
    view.descending = false;
    online_test_order(&view, order);
    T_STREQ(order, "cba");
    view = (onlineListView_t){ .sort = ONLINE_SORT_GAME };
    online_test_order(&view, order);
    T_STREQ(order, "bca"); /* DotA, Footmen, Twisted */
    view.sort = ONLINE_SORT_HOST;
    online_test_order(&view, order);
    T_STREQ(order, "cab"); /* Ashley, Grubby, moon: case is ignored */
    view.sort = ONLINE_SORT_AGE;
    online_test_order(&view, order);
    T_STREQ(order, "abc"); /* newest first */
    view.descending = true;
    online_test_order(&view, order);
    T_STREQ(order, "cba");
}

/* Equal keys fall back to the newest room, then the address, so two refreshes give one order; a host from before the
 * "created" attribute (0) sorts as the oldest. */
TEST(online_list, ties_and_unknown_ages_keep_a_fixed_order) {
    menuLanGame_t games[3] = {
        { .address = "eos:z", .hostname = "Same", .created = 0 },
        { .address = "eos:y", .hostname = "Same", .created = 100 },
        { .address = "eos:x", .hostname = "Same", .created = 100 },
    };
    onlineListView_t view = { .sort = ONLINE_SORT_GAME };
    uint32_t order[3];
    T_EQ(OnlineList_Order(&view, games, 3, order), 3u);
    T_EQ(order[0], 2u); T_EQ(order[1], 1u); T_EQ(order[2], 0u);
    view.sort = ONLINE_SORT_AGE;
    T_EQ(OnlineList_Order(&view, games, 3, order), 3u);
    T_EQ(order[2], 0u);
}

TEST(online_list, age_reads_as_new_minutes_hours_days_or_unknown) {
    char age[16];
    OnlineList_Age(0, ONLINE_TEST_NOW, age, sizeof(age));
    T_STREQ(age, "?");
    OnlineList_Age(ONLINE_TEST_NOW - 59, ONLINE_TEST_NOW, age, sizeof(age));
    T_STREQ(age, "new");
    OnlineList_Age(ONLINE_TEST_NOW + 300, ONLINE_TEST_NOW, age, sizeof(age));
    T_STREQ(age, "new"); /* the host's clock is ahead */
    OnlineList_Age(ONLINE_TEST_NOW - 61 * 60, ONLINE_TEST_NOW, age, sizeof(age));
    T_STREQ(age, "1 h");
    OnlineList_Age(ONLINE_TEST_NOW - 3599, ONLINE_TEST_NOW, age, sizeof(age));
    T_STREQ(age, "59 min");
    OnlineList_Age(ONLINE_TEST_NOW - 2 * 86400, ONLINE_TEST_NOW, age, sizeof(age));
    T_STREQ(age, "2 d");
}

/* The row's four tab-separated cells, tinted by the player's copy of the map; the longest names still leave the
 * age cell in a list item's name. */
TEST(online_list, row_cells_say_players_game_host_age_and_map_state) {
    char row[sizeof(((uiMapListItem_t *)0)->name)];
    menuLanGame_t g = online_test_games[0];
    OnlineList_Row(&g, ONLINE_TEST_NOW, row, sizeof(row));
    T_STREQ(row, "|cffff60604/4\tTwisted Meadows\tGrubby\tnew"); /* full: the count is red */
    OnlineList_Row(&online_test_games[1], ONLINE_TEST_NOW, row, sizeof(row));
    T_STREQ(row, "|cff99ccff3/10\t|cff99ccffDotA Allstars (FFA)\t|cff99ccffmoon\t|cff99ccff10 min"); /* downloads */
    memset(g.hostname, 'N', sizeof(g.hostname) - 1);
    memset(g.host, 'H', sizeof(g.host) - 1);
    g.map = MENU_GAME_MAP_DIFFERENT;
    OnlineList_Row(&g, ONLINE_TEST_NOW, row, sizeof(row));
    T_ASSERT(strlen(row) < sizeof(row) - 1);
    T_ASSERT(strstr(row, "\t|cffffa040new") != NULL);
    g = (menuLanGame_t){ .mapname = "Maps\\x.w3m", .slots = 2 };
    OnlineList_Row(&g, ONLINE_TEST_NOW, row, sizeof(row));
    T_STREQ(row, "0/2\tMaps\\x.w3m\t?\t?"); /* an older host: no name, host or age */
}

TEST(online_list, header_marks_the_sorted_column_and_its_direction) {
    onlineListView_t view = { .sort = ONLINE_SORT_HOST };
    char header[80];
    OnlineList_Header(&view, header, sizeof(header));
    T_STREQ(header, "Players\tGame\t|cffffffffHost +\tAge");
    view = (onlineListView_t){ .sort = ONLINE_SORT_PLAYERS, .descending = true };
    OnlineList_Header(&view, header, sizeof(header));
    T_STREQ(header, "|cffffffffPlayers -\tGame\tHost\tAge");
}

/* Join takes a game whose map is installed in the host's version or downloads after joining (Online_Join's rule),
 * with a free slot; another version, a map that cannot download and a full room keep it off. */
TEST(online_list, join_takes_installed_and_downloadable_maps_with_a_free_slot) {
    menuLanGame_t g = { .players = 1, .slots = 2, .map = MENU_GAME_MAP_SAME };
    T_ASSERT(OnlineList_Joinable(&g));
    g.map = MENU_GAME_MAP_MISSING;
    T_ASSERT(OnlineList_Joinable(&g));
    g.map = MENU_GAME_MAP_DIFFERENT;
    T_ASSERT(!OnlineList_Joinable(&g));
    g.map = MENU_GAME_MAP_UNSAFE;
    T_ASSERT(!OnlineList_Joinable(&g));
    g.map = MENU_GAME_MAP_SAME, g.players = 2;
    T_ASSERT(!OnlineList_Joinable(&g));
    onlineListView_t view = { .have_map = true };
    g.players = 1, g.map = MENU_GAME_MAP_UNSAFE;
    T_ASSERT(!OnlineList_Matches(&view, &g)); /* Maps I Have shows only the host's version */
    g.map = MENU_GAME_MAP_SAME;
    T_ASSERT(OnlineList_Matches(&view, &g));
}
