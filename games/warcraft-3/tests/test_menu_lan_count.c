/* test_menu_lan_count.c — the LAN list writes after a game's name how many of its slots are taken, in the glue gold,
 * as 1.29.2 does (issue #730, measured 2026-12-13 with tools/oww.py retail --lan): "(1/2)" with the host alone on a
 * two-player map, "(2/2)" once the other row is a computer or closed, "(1/4)" on a four-player map, and "(13/24)"
 * with the host alone under Full Observers or Referees (twelve rows, eleven of them Open), before " (observers)".
 * GlobalStrings has no key for it. The Open rows come with the host's LAN reply (test_server_lan_count.c); a running
 * game listed for a rejoin shows none. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "common/game_options.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

typedef struct { uint32_t slots, open, options; char game[17]; } mlc_game_t;

static mlc_game_t const mlc_games[] = {
    { 2, 1, 0, "" },                    /* Booty Bay, the host alone */
    { 2, 0, 0, "" },                    /* the other row a computer or closed */
    { 4, 3, 0, "" },                    /* a four-player map, the host alone */
    { 12, 11, WC3_MAP_OBSERVERS, "" },  /* Full Observers, the host alone */
    { 12, 11, WC3_MAP_REFEREES, "" },   /* Referees, the host alone */
    { 2, 0, 0, "00000000000000aa" },    /* running, listed for a rejoin */
};

static bool mlc_server(uint32_t index, menuLanGame_t *out) {
    if (index >= sizeof(mlc_games) / sizeof(mlc_games[0])) return false;
    *out = (menuLanGame_t){ .hostname = "Booty Bay", .mapname = "Maps\\Melee\\TwinRivers.w3m", .host = "ahost",
                            .maxPlayers = 2, .slots = mlc_games[index].slots, .open = mlc_games[index].open,
                            .options = mlc_games[index].options, .rejoin = mlc_games[index].game[0] != '\0' };
    snprintf(out->game, sizeof(out->game), "%s", mlc_games[index].game);
    snprintf(out->address, sizeof(out->address), "192.0.2.%u:6112", (unsigned)index + 1);
    return true;
}
static uint32_t mlc_count(void) { return sizeof(mlc_games) / sizeof(mlc_games[0]); }
static void mlc_refresh(void) {}

TEST(menu_lan_count, the_lan_list_writes_the_taken_slots_after_the_name) {
    menuImport_t saved = mi;
    frameDef_t *root, *box;
    uiMapListState_t const *list;

    test_glue_setup();
    mi.LAN_RefreshServers = mlc_refresh, mi.LAN_NumServers = mlc_count, mi.LAN_Server = mlc_server;
    Cmd_ExecuteString("menu_joinserver");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &lanJoinScreen);
    root = UI_FindFrame("LocalMultiplayerJoin");
    root = root ? UI_FindChildFrame(root, "GameListContainer") : NULL;
    T_NOT_NULL(box = root ? UI_FindChildFrame(root, "MapListBox") : NULL);
    T_NOT_NULL(list = box ? box->MapListControl.State : NULL);
    if (list && list->count == mlc_count()) {
        char name[128];
        snprintf(name, sizeof(name), UI_GetString("GAMENAME"), "ahost");
        T_ASSERT(strstr(list->items[0].name, "|cfffcd312 (1/2)|r") != NULL);
        T_ASSERT(!strncmp(list->items[0].name, name, strlen(name)));
        T_ASSERT(strstr(list->items[1].name, "|cfffcd312 (2/2)|r") != NULL);
        T_ASSERT(strstr(list->items[2].name, "|cfffcd312 (1/4)|r") != NULL);
        T_ASSERT(strstr(list->items[3].name, "|cfffcd312 (13/24)|r|cfffcd312 (fixture observers)|r") != NULL);
        T_ASSERT(strstr(list->items[4].name, "|cfffcd312 (13/24)|r|cfffcd312 (fixture referees)|r") != NULL);
        T_ASSERT(strchr(list->items[5].name, '/') == NULL);
    } else {
        T_ASSERT(!"the LAN list does not hold one row per game");
    }
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
