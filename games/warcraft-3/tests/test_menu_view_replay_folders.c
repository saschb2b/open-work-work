/* test_menu_view_replay_folders.c — the View Replay screen's folders (screens/view_replay.c), as 1.29.2 shows its
 * Autosaved folder: folders first with a folder icon and the first row selected, a double click opens one, whose
 * first row "(up one level)" is selected and goes back with the folder left selected; a folder shows no map and
 * cannot be watched; a replay in a folder is watched by its name in the replays folder. After a replay the player
 * returns to the Single Player menu. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
extern char captured_command[8192];

/* The replays folder: Autosaved holds Custom, which holds one replay. */
static uint32_t mvf_list(cstring_t dir, string_t out, uint32_t size) {
    static struct { cstring_t dir; char names[64]; uint32_t count; } const folders[] = {
        { "", "Autosaved/\0LastReplay\0", 2 },
        { "Autosaved", "Custom/\0", 1 },
        { "Autosaved/Custom", "Replay_2026_12_13_0901\0", 1 },
    };
    FOR_LOOP(i, sizeof(folders) / sizeof(*folders)) {
        if (strcmp(dir, folders[i].dir)) continue;
        T_ASSERT(size >= sizeof(folders[i].names));
        memcpy(out, folders[i].names, sizeof(folders[i].names));
        return folders[i].count;
    }
    return out[0] = '\0', 0;
}

static bool mvf_read(cstring_t name, replayHeader_t *hdr) {
    if (strcmp(name, "Autosaved/Custom/Replay_2026_12_13_0901") && strcmp(name, "LastReplay")) return false;
    *hdr = (replayHeader_t){ .version = BZ_REPLAY_VERSION, .duration = 37000, .num_players = 1,
                             .map = "Maps\\(2)BootyBay.w3m", .map_name = "Booty Bay" };
    return true;
}

static frameDef_t *mvf_frame(cstring_t name) { return UI_FindChildFrame(UI_FindFrame("ViewReplayScreen"), name); }

TEST(menu_view_replay, opens_folders_and_goes_back_up) {
    menuImport_t saved = mi;
    frameDef_t *ok, *list, *note;
    uiMapListState_t const *rows;

    test_glue_setup();
    mi.ListReplays = mvf_list;
    mi.ReadReplay = mvf_read;
    Cmd_ExecuteString("menu_view_replay");
    test_glue_tick(667);
    test_glue_tick(1000);
    list = mvf_frame("MapListBox");
    ok = mvf_frame("OKButton");
    T_NOT_NULL(list);
    T_NOT_NULL(ok);
    if (!list || !ok || !(rows = list->MapListControl.State)) {
        mi = saved;
        return;
    }
    /* the folder first, selected: no map, and View Replay cannot watch it */
    T_EQ(rows->count, 2u);
    T_STREQ(rows->items[0].name, "Autosaved");
    T_EQ(rows->items[0].kind, UI_MAP_ITEM_FOLDER);
    T_STREQ(rows->items[1].name, "LastReplay\tBooty Bay\t\t0:37"); /* its header lists no player */
    T_EQ(rows->items[1].kind, UI_MAP_ITEM_MAP); /* retail's map icon, without a player count */
    T_EQ(rows->selected, 0u);
    T_ASSERT(ok->disabled);
    T_STREQ(UI_FindChildFrame(mvf_frame("MapInfoPane"), "MapDescValue")->Text, " ");
    T_ASSERT((note = UI_FindChildFrame(mvf_frame("MapInfoPane"), "ViewReplayNote")) && !strcmp(note->Text, " "));
    T_ASSERT(UI_FindChildFrame(mvf_frame("MapInfoPane"), "MaxPlayersIcon")->hidden); /* no map, no map icon */
    T_STREQ(list->MapListControl.ActivateCommand, "menu_replay_open");
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_replay_watch");
    T_STREQ(captured_command, "");

    /* a double click opens it: "(up one level)" first and selected */
    Cmd_ExecuteString("menu_replay_open");
    T_EQ(rows->count, 2u);
    T_STREQ(rows->items[0].name, "Fixture (up one level)");
    T_EQ(rows->items[0].kind, UI_MAP_ITEM_PARENT);
    T_STREQ(rows->items[1].name, "Custom");
    T_EQ(rows->selected, 0u);
    Cmd_ExecuteString("menu_replay_select 1");
    Cmd_ExecuteString("menu_replay_open");
    T_EQ(rows->count, 2u);
    T_STREQ(rows->items[1].name, "Replay_2026_12_13_0901\tBooty Bay\t\t0:37");

    /* a replay in a folder: its map, and it is watched by its name in the replays folder */
    Cmd_ExecuteString("menu_replay_select 1");
    T_ASSERT(!ok->disabled);
    T_STREQ(UI_FindChildFrame(mvf_frame("MapInfoPane"), "MapNameValue")->Text, "Booty Bay");
    T_ASSERT(!UI_FindChildFrame(mvf_frame("MapInfoPane"), "MaxPlayersIcon")->hidden);
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_replay_open");
    T_STREQ(captured_command, "replay \"Autosaved/Custom/Replay_2026_12_13_0901\"\n");

    /* up twice: each time the folder just left is selected */
    Cmd_ExecuteString("menu_replay_select 0");
    Cmd_ExecuteString("menu_replay_open");
    T_STREQ(rows->items[rows->selected].name, "Custom");
    Cmd_ExecuteString("menu_replay_select 0");
    Cmd_ExecuteString("menu_replay_open");
    T_STREQ(rows->items[rows->selected].name, "Autosaved");
    T_EQ(rows->count, 2u);

    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* Leaving a replay (the client's menu_replay_ended) returns to the Single Player menu, where View Replay is. */
TEST(menu_view_replay, a_replay_returns_to_the_single_player_menu) {
    uiScreen_t const *single;
    test_glue_setup();
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    single = UI_GetCurrentScreen();
    Cmd_ExecuteString("menu_main");
    test_glue_tick(667);
    T_ASSERT(UI_GetCurrentScreen() != single);
    Cmd_ExecuteString("menu_replay_ended");
    test_glue_tick(667);
    T_ASSERT(UI_GetCurrentScreen() == single);
    Cmd_ExecuteString("menu_ingame");
}
