/* test_menu_saved_games.c - the Load Saved Game panel (menu/screens/saved_games.c, issues #2968 and #2962): the automatic
 * saves stand first and say so, the newest save of all is selected as the panel opens, a pop-up sets how often a solo
 * game saves itself, and a line tells of the saves that another version of the game made. What a list row loads and
 * deletes is in test_menu_fdf.c and test_menu_list_activation.c. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

#define MSV_KEY_DOWN 141 // the menu's key code of the down arrow

/* The saves folder of a test and its sv_autosave. */
static struct {
    cstring_t names; /* newest first, as the engine lists them, a '/' between two */
    char autosave[16], deleted[64];
    cstring_t (*cvar)(cstring_t, cstring_t);
} msv;

static uint32_t msv_list(string_t out, uint32_t size) {
    uint32_t count = 0, used = 0;
    for (cstring_t name = msv.names; *name;) {
        size_t const length = strcspn(name, "/");
        if (length != strlen(msv.deleted) || strncmp(name, msv.deleted, length)) {
            T_ASSERT(used + length + 2 <= size);
            memcpy(out + used, name, length);
            used += (uint32_t)length;
            out[used++] = '\0';
            count++;
        }
        name += length + (name[length] == '/');
    }
    out[used] = '\0';
    return count;
}

/* A save named "old…" is another version's, one named "torn…" a damaged file. */
static bool msv_foreign(cstring_t name) { return !strncmp(name, "old", 3); }
static bool msv_map(cstring_t name, string_t out, uint32_t size) {
    if (msv_foreign(name) || !strncmp(name, "torn", 4)) return false;
    snprintf(out, size, "Maps\\Campaign\\Human02.w3m");
    return true;
}
static bool msv_delete(cstring_t name) { snprintf(msv.deleted, sizeof(msv.deleted), "%s", name); return true; }
static void msv_load(cstring_t name) { (void)name; }
static cstring_t msv_cvar(cstring_t name, cstring_t fallback) {
    return !strcmp(name, "sv_autosave") ? msv.autosave : msv.cvar(name, fallback);
}
static void msv_cvar_set(cstring_t name, cstring_t value) {
    if (!strcmp(name, "sv_autosave")) snprintf(msv.autosave, sizeof(msv.autosave), "%s", value);
}

/* Opens the panel on the saves `names` and returns its list. */
static uiMapListState_t const *msv_open(cstring_t names, cstring_t autosave) {
    frameDef_t const *list;
    memset(&msv, 0, sizeof(msv));
    test_glue_setup();
    msv.names = names, msv.cvar = mi.Cvar_String;
    snprintf(msv.autosave, sizeof(msv.autosave), "%s", autosave);
    mi.ListSaves = msv_list, mi.GetSaveMap = msv_map, mi.SaveIsForeign = msv_foreign, mi.DeleteSave = msv_delete;
    mi.LoadSavedGame = msv_load, mi.Cvar_String = msv_cvar, mi.Cvar_Set = msv_cvar_set;
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_single_player_saved_games");
    T_NOT_NULL(list = UI_FindFrame("SavedGamesList"));
    T_NOT_NULL(list->MapListControl.State);
    return list->MapListControl.State;
}

static bool msv_enabled(cstring_t name) { return !UI_FindChildFrame(UI_FindFrame(name), "LoadSavedButton")->disabled; }
static cstring_t msv_title(void) { return UI_PopupTitleTextFrame(UI_FindFrame("SavedGamesAutosaveMenu"))->Text; }

TEST(menu_saved_games, automatic_saves_stand_first_and_the_newest_of_all_is_selected) {
    menuImport_t saved = mi;
    uiMapListState_t const *rows = msv_open("Human02_2026-12-26_14-35-12/~Human02_2026-12-26_14-30-00/quick/"
                                            "~Orc01_2026-12-25_20-00-00/~mine", "5");

    T_EQ(rows->count, 5u);
    T_STREQ(rows->items[0].name, "Automatic: Human02_2026-12-26_14-30-00");
    T_STREQ(rows->items[0].path, "~Human02_2026-12-26_14-30-00");
    T_STREQ(rows->items[1].name, "Automatic: Orc01_2026-12-25_20-00-00");
    T_STREQ(rows->items[2].name, "Human02_2026-12-26_14-35-12");
    T_STREQ(rows->items[3].name, "Quick Save");
    T_STREQ(rows->items[4].name, "~mine"); /* the mark without the moment: a player's own */
    T_EQ(rows->selected, 2u);

    rows = msv_open("~Human02_2026-12-26_14-40-00/Human02_2026-12-26_14-35-12", "5");
    T_EQ(rows->count, 2u);
    T_EQ(rows->selected, 0u);
    T_ASSERT(msv_enabled("SavedGamesLoad") && msv_enabled("SavedGamesDelete"));
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* A question about deleting a save, answered with No, brought the selection back to the first row. */
TEST(menu_saved_games, the_selection_stays_until_the_next_visit) {
    menuImport_t saved = mi;
    uiMapListState_t const *rows = msv_open("a/b/c", "5");

    singlePlayerMenuScreen.key_event(MSV_KEY_DOWN, true);
    singlePlayerMenuScreen.key_event(MSV_KEY_DOWN, true);
    T_EQ(rows->selected, 2u);
    Cmd_ExecuteString("menu_single_player_save_delete_confirm");
    Cmd_ExecuteString("menu_single_player_saved_games"); /* No */
    T_EQ(rows->selected, 2u);

    Cmd_ExecuteString("menu_single_player_save_delete_confirm");
    Cmd_ExecuteString("menu_single_player_save_delete"); /* Yes: the newest is selected then */
    T_STREQ(msv.deleted, "c");
    T_EQ(rows->count, 2u);
    T_EQ(rows->selected, 0u);

    Cmd_ExecuteString("menu_single_player_save_select 1");
    T_EQ(rows->selected, 1u);
    Cmd_ExecuteString("menu_game"); /* Back */
    Cmd_ExecuteString("menu_single_player_saved_games");
    T_EQ(rows->selected, 0u);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

TEST(menu_saved_games, the_pop_up_sets_how_often_a_game_saves_itself) {
    static struct { cstring_t value, title; } const cases[] = {
        { "0", "OFF" }, { "5", "Every 5 minutes" }, { "7", "Every 7 minutes" }, { "1", "Every minute" },
    };
    menuImport_t saved = mi;
    frameDef_t *menu;

    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        msv_open("a", cases[i].value);
        T_STREQ(msv_title(), cases[i].title);
    }
    T_NOT_NULL(menu = UI_PopupMenuOf(UI_FindFrame("SavedGamesAutosaveMenu")));
    T_STREQ(menu->OnClick, "menu_autosave %u"); /* with the entry's value, not its row */
    T_EQ(menu->Menu.ItemCount, 4u);
    FOR_LOOP(i, 4) T_EQ(menu->Menu.Items[i].value, (int32_t)(i * 5));
    T_STREQ(menu->Menu.Items[0].text, "OFF");
    T_STREQ(menu->Menu.Items[3].text, "Every 15 minutes");

    Cmd_ExecuteString("menu_autosave 15");
    T_STREQ(msv.autosave, "15");
    T_STREQ(msv_title(), "Every 15 minutes");
    Cmd_ExecuteString("menu_autosave 0");
    T_STREQ(msv.autosave, "0");
    T_STREQ(msv_title(), "OFF");
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* They were left out of the list without a word, so a player whose save was gone after an update found no reason. */
TEST(menu_saved_games, saves_of_another_version_are_told_of) {
    static struct { cstring_t names, note; uint32_t rows; } const cases[] = {
        { "a/torn", NULL, 1 },
        { "a/old", "One save was made with another version of the game and cannot be loaded.", 1 },
        { "old/old2/torn", "2 saves were made with another version of the game and cannot be loaded.", 0 },
    };
    menuImport_t saved = mi;

    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        uiMapListState_t const *rows = msv_open(cases[i].names, "5");
        frameDef_t const *note = UI_FindFrame("SavedGamesNote"), *empty = UI_FindFrame("SavedGamesEmpty");
        T_EQ(rows->count, cases[i].rows);
        T_EQ(note->hidden, !cases[i].note);
        if (cases[i].note) T_STREQ(note->Text, cases[i].note);
        T_EQ(empty->hidden, cases[i].rows != 0);
        T_EQ(msv_enabled("SavedGamesLoad"), cases[i].rows != 0);
        T_EQ(msv_enabled("SavedGamesDelete"), cases[i].rows != 0);
    }
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
