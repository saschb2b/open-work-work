/* test_menu_lan_version.c — the LAN list and games of another version of the program (issue #3457,
 * docs/architecture/lan-versions.md). The row names the host's version, and Join says who has to update instead of
 * asking a host that cannot answer. Such a game used to stand in the list like any other, and Join did nothing for ten
 * seconds. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

/* What each host of the list says about itself. */
static struct { cstring_t host, version; uint8_t net; } const mlv_hosts[] = {
    { "same", "9.9.9", MENU_GAME_NET_SAME },   /* another release of the same protocol: they play together */
    { "older", "0.30.0", MENU_GAME_NET_OLDER },
    { "oldest", "", MENU_GAME_NET_OLDER },     /* from before the hosts named their version */
    { "newer", "9.9.9", MENU_GAME_NET_NEWER },
};
#define MLV_HOSTS (sizeof(mlv_hosts) / sizeof(mlv_hosts[0]))

static uint32_t mlv_joined;

static uint32_t mlv_count(void) { return MLV_HOSTS; }
static void mlv_refresh(void) {}
static void mlv_connect(uint32_t index) { mlv_joined = index; }
static bool mlv_server(uint32_t index, menuLanGame_t *out) {
    if (index >= MLV_HOSTS) return false;
    *out = (menuLanGame_t){ .hostname = "Twin Rivers", .mapname = "Maps\\Melee\\TwinRivers.w3m", .slots = 2, .open = 1,
                            .net = mlv_hosts[index].net };
    snprintf(out->host, sizeof(out->host), "%s", mlv_hosts[index].host);
    snprintf(out->version, sizeof(out->version), "%s", mlv_hosts[index].version);
    snprintf(out->address, sizeof(out->address), "192.0.2.%u:6112", (unsigned)index + 1);
    return true;
}

static void mlv_open(void) {
    test_glue_setup();
    mi.LAN_RefreshServers = mlv_refresh, mi.LAN_NumServers = mlv_count, mi.LAN_Server = mlv_server;
    mi.LAN_ConnectServer = mlv_connect, mi.version = "0.31.0";
    mlv_joined = UINT32_MAX;
    Cmd_ExecuteString("menu_joinserver");
    test_glue_tick(667);
    test_glue_tick(1000);
}

/* Leaves the list empty: its rows and the selected one outlive the screen, and the fixture's own import, which knows no
 * hosts to ask, would never clear them for the next test. */
static uint32_t mlv_none(void) { return 0; }
static void mlv_close(void) {
    mi.LAN_NumServers = mlv_none;
    test_glue_tick(16);
    Cmd_ExecuteString("menu_ingame");
}

/* Selects a row, joins it and returns the text of the box over the list, or NULL when no box stands there. */
static cstring_t mlv_join(uint32_t index) {
    char command[32];
    frameDef_t *box, *text;
    snprintf(command, sizeof(command), "menu_lan_select %u", (unsigned)index);
    Cmd_ExecuteString(command);
    test_glue_tick(16);
    Cmd_ExecuteString("menu_lan_join");
    test_glue_tick(16);
    box = UI_FindFrame("DialogWar3");
    text = box ? UI_FindChildFrame(box, "DialogText") : NULL;
    return box && !box->hidden && text ? text->Text : NULL;
}

TEST(menu_lan_version, a_row_of_another_version_says_so) {
    menuImport_t saved = mi;
    uiMapListState_t const *list;
    frameDef_t *box, *root;

    mlv_open();
    T_ASSERT(UI_GetCurrentScreen() == &lanJoinScreen);
    root = UI_FindFrame("LocalMultiplayerJoin");
    box = root ? UI_FindChildFrame(UI_FindChildFrame(root, "GameListContainer"), "MapListBox") : NULL;
    list = box ? box->MapListControl.State : NULL;
    T_NOT_NULL(list);
    if (list) {
        T_EQ(list->count, MLV_HOSTS);
        T_NULL(strstr(list->items[0].name, "version"));
        T_NOT_NULL(strstr(list->items[1].name, "Local Game (older) (version 0.30.0)"));
        T_NOT_NULL(strstr(list->items[2].name, "Local Game (oldest) (older version)"));
        T_NOT_NULL(strstr(list->items[3].name, "Local Game (newer) (version 9.9.9)"));
        FOR_LOOP(i, 3) T_ASSERT(!strncmp(list->items[i + 1].name, "|cff", 4)); /* the whole row stands out */
    }
    mlv_close();
    mi = saved;
}

TEST(menu_lan_version, join_says_who_has_to_update) {
    menuImport_t saved = mi;
    cstring_t text;

    mlv_open();
    T_NOT_NULL(text = mlv_join(1));
    if (text) T_NOT_NULL(strstr(text, "0.30.0"));
    if (text) T_NOT_NULL(strstr(text, "you have 0.31.0"));
    if (text) T_NOT_NULL(strstr(text, "The host has to update"));
    mlv_close();

    mlv_open();
    T_NOT_NULL(text = mlv_join(2));
    if (text) T_NOT_NULL(strstr(text, "older version"));
    if (text) T_NOT_NULL(strstr(text, "The host has to update"));
    mlv_close();

    mlv_open();
    T_NOT_NULL(text = mlv_join(3));
    if (text) T_NOT_NULL(strstr(text, "9.9.9"));
    if (text) T_NOT_NULL(strstr(text, "Update your game"));
    T_EQ(mlv_joined, UINT32_MAX); /* none of them was asked */
    mlv_close();
    mi = saved;
}

TEST(menu_lan_version, another_release_of_the_same_protocol_is_joined) {
    menuImport_t saved = mi;

    mlv_open();
    T_NULL(mlv_join(0));
    T_EQ(mlv_joined, 0u);
    mlv_close();
    mi = saved;
}
