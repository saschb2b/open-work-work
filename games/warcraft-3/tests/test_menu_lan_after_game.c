/* test_menu_lan_after_game.c — the LAN screens after a game. The client suspends the menu at every map load
 * (CL_SuspendMenu: M_Shutdown clears every frame) and resumes it after (M_Init), so the LAN list's game list, the
 * create screen's map list and both map panes, which the screens clone into their containers, must be cloned anew;
 * they were skipped while the pointers to the cleared clones remained. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

static bool mlag_server(uint32_t index, menuLanGame_t *out) {
    if (index) return false;
    *out = (menuLanGame_t){ .address = "192.0.2.1:6112", .hostname = "hosty", .mapname = "Maps\\Melee\\TwinRivers.w3m",
                            .maxPlayers = 2 };
    return true;
}
static uint32_t mlag_count(void) { return 1; }
static void mlag_refresh(void) {}

/* `child` of `parent` in the frame tree whose root is `root`. */
static frameDef_t *mlag_frame(cstring_t root, cstring_t parent, cstring_t child) {
    frameDef_t *f = UI_FindFrame(root);
    f = f ? UI_FindChildFrame(f, parent) : NULL;
    return f ? UI_FindChildFrame(f, child) : NULL;
}

/* The screen opened by `command`, after the glue's transition. */
static void mlag_open(cstring_t command) {
    Cmd_ExecuteString(command);
    test_glue_tick(667);
    test_glue_tick(1000);
}

TEST(menu_lan_after_game, the_lan_screens_clone_their_lists_again_after_a_game) {
    menuImport_t saved = mi;
    frameDef_t *box;

    test_glue_setup();
    mi.LAN_RefreshServers = mlag_refresh, mi.LAN_NumServers = mlag_count, mi.LAN_Server = mlag_server;
    FOR_LOOP(round, 2) { /* round 1 comes back from a game */
        M_Init();
        mlag_open("menu_joinserver");
        T_ASSERT(UI_GetCurrentScreen() == &lanJoinScreen);
        box = mlag_frame("LocalMultiplayerJoin", "GameListContainer", "MapListBox");
        T_NOT_NULL(box);
        if (box) T_EQ(box->MapListControl.State->count, 1u);
        T_NOT_NULL(mlag_frame("LocalMultiplayerJoin", "MapInfoPaneContainer", "MapNameValue"));
        mlag_open("menu_startserver");
        T_NOT_NULL(mlag_frame("LocalMultiplayerCreate", "MapListContainer", "MapListBox"));
        T_NOT_NULL(mlag_frame("LocalMultiplayerCreate", "MapInfoPaneContainer", "MapNameValue"));
        M_Shutdown(); /* the map loads */
    }
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
