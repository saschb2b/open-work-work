/* test_menu_lan_options.c — the LAN list tags a game by its Observers option (issue #556), as 1.29.2 does, measured
 * on 2026-12-13 with two LAN instances: Full Observers ends the row in GlobalStrings' GAMELIST_OBSERVERS
 * (" (observers)"), Referees in GAMELIST_REFEREES (" (referees)"), both in the glue gold; Observers on Defeat and No
 * Observers add nothing. The options word comes with the host's LAN reply (test_server_lan_options.c). */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "common/game_options.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

#define MLAN_GAMES 4 // one LAN game per row of the Observers popup

/* One game per Observers popup row, in AdvancedOptionsPane.fdf's order, each hosted by "hosty". */
static bool mlan_server(uint32_t index, menuLanGame_t *out) {
    if (index >= MLAN_GAMES) return false;
    *out = (menuLanGame_t){ .hostname = "hosty", .mapname = "Maps\\Melee\\TwinRivers.w3m", .maxPlayers = 2,
                            .options = wc3_option_observers[index].flags };
    snprintf(out->address, sizeof(out->address), "192.0.2.%u:6112", (unsigned)index + 1);
    return true;
}
static uint32_t mlan_count(void) { return MLAN_GAMES; }

/* `child` of `parent` in the LAN list's own frame tree: the create screen has frames of the same names
 * (MapInfoPaneContainer), so a search starts at the list's root. */
static frameDef_t *mlan_frame(cstring_t parent, cstring_t child) {
    frameDef_t *root = UI_FindFrame("LocalMultiplayerJoin");
    root = root ? UI_FindChildFrame(root, parent) : NULL;
    return root ? UI_FindChildFrame(root, child) : NULL;
}
static void mlan_refresh(void) {}

TEST(menu_lan_options, the_lan_list_tags_observers_and_referees) {
    menuImport_t saved = mi;
    uiMapListState_t const *list;
    frameDef_t *box, *creator, *title;

    test_glue_setup();
    mi.LAN_RefreshServers = mlan_refresh, mi.LAN_NumServers = mlan_count, mi.LAN_Server = mlan_server;
    Cmd_ExecuteString("menu_joinserver");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &lanJoinScreen);
    box = mlan_frame("GameListContainer", "MapListBox");
    T_NOT_NULL(box);
    list = box ? box->MapListControl.State : NULL;
    T_NOT_NULL(list);
    if (list) {
        T_EQ(list->count, MLAN_GAMES);
        T_STREQ(list->items[0].name, "hosty|cfffcd312 (fixture observers)|r"); /* Full Observers */
        T_STREQ(list->items[1].name, "hosty"); /* Observers on Defeat */
        T_STREQ(list->items[2].name, "hosty|cfffcd312 (fixture referees)|r"); /* Referees */
        T_STREQ(list->items[3].name, "hosty"); /* No Observers */
    }
    /* The tag is the list's: Game Creator and the map pane's title name the host alone. */
    Cmd_ExecuteString("menu_lan_select 0");
    test_glue_tick(100);
    T_NOT_NULL(creator = UI_FindFrame("GameCreatorValue"));
    if (creator) T_STREQ(creator->Text, "hosty");
    T_NOT_NULL(title = mlan_frame("MapInfoPaneContainer", "MapNameValue"));
    if (title) T_STREQ(title->Text, "hosty");
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
