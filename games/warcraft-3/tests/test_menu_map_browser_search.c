/* test_menu_map_browser_search.c — a misspelled name in Online Maps (docs/map-browser.md, #2911): the search names
 * the corrected words for the site to try, and the list puts the maps that came back in groups of closeness to what
 * was typed, with a grey note where each group starts. client/cl_mapsite.c is faked: its commands are recorded and
 * its rows are the test's. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

static menuMapSite_t mbs_site;
static menuMapSiteRow_t mbs_rows[6];
static char mbs_log[1024]; /* the mapsite_* commands the screen ran */

static void mbs_status(menuMapSite_t *out) { *out = mbs_site; }
static bool mbs_row(uint32_t index, menuMapSiteRow_t *out) { return index < mbs_site.count && (*out = mbs_rows[index], true); }

static void mbs_exec(cstring_t text) {
    size_t const len = strlen(mbs_log);
    if (text && !strncmp(text, "mapsite_", 8)) snprintf(mbs_log + len, sizeof(mbs_log) - len, "%s", text);
    else if (text) Cmd_ExecuteString(text);
}

/* The site's answer to query: these names, in its order, ids from 1. */
static void mbs_answer(cstring_t query, cstring_t const *names, uint32_t count) {
    uint32_t const serial = mbs_site.serial + 1;
    mbs_site = (menuMapSite_t){ .serial = serial, .count = count, .page = 1, .pages = 1, .available = true };
    snprintf(mbs_site.query, sizeof(mbs_site.query), "%s", query);
    FOR_LOOP(i, count) {
        mbs_rows[i] = (menuMapSiteRow_t){ .id = i + 1, .players = 8 };
        snprintf(mbs_rows[i].name, sizeof(mbs_rows[i].name), "%s", names[i]);
    }
    test_glue_tick(16);
}

/* Opens the browser with the fakes; its list, or NULL. */
static uiMapListState_t const *mbs_open(void) {
    frameDef_t *box;
    test_glue_setup();
    memset(&mbs_site, 0, sizeof(mbs_site)), mbs_log[0] = '\0';
    mbs_site.available = true;
    mi.Cmd_ExecuteText = mbs_exec;
    mi.MapSiteStatus = mbs_status;
    mi.MapSiteRow = mbs_row;
    Cmd_ExecuteString("menu_map_browser");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &mapBrowserScreen);
    T_NOT_NULL(box = UI_FindChildFrame(UI_FindFrame("MapBrowser"), "MapListBox"));
    return box ? box->MapListControl.State : NULL;
}

TEST(menu_map_browser_search, near_matches_are_ranked_and_say_so) {
    static cstring_t const names[] = { "Battle Ships", "Battle Tanks 8.75", "Tank Arena", "Battle Tanks 6.0" };
    static cstring_t const found[] = { "Battlefield Tanks", "Battle Tankz", "Battle Tanks" };
    menuImport_t saved = mi;
    uiMapListState_t const *list = mbs_open();
    if (!list) { mi = saved; return; }

    mbs_answer("batle tnaks", names, 4);
    T_EQ(list->count, 6u);
    T_STREQ(list->items[0].name, "No map named \"batle tnaks\". Closest matches:");
    T_STREQ(list->items[1].name, "Battle Tanks 8.75"); /* the site's order within a group */
    T_STREQ(list->items[2].name, "Battle Tanks 6.0");
    T_STREQ(list->items[3].name, "With some of the words:");
    T_STREQ(list->items[4].name, "Battle Ships");
    T_STREQ(list->items[5].name, "Tank Arena");
    T_EQ(list->selected, 1u); /* the first map, not the note */

    /* a row's commands name the client's row, whatever its place in the list */
    mbs_log[0] = '\0';
    Cmd_ExecuteString("menu_mapsite_select 2");
    T_NOT_NULL(strstr(mbs_log, "mapsite_select 3\n"));
    Cmd_ExecuteString("menu_mapsite_get");
    T_NOT_NULL(strstr(mbs_log, "mapsite_get 3\n"));
    Cmd_ExecuteString("menu_mapsite_select 3"); /* over the note */
    T_EQ(list->selected, 4u);
    T_NOT_NULL(strstr(mbs_log, "mapsite_select 0\n"));

    /* maps with the words in their name need no note; a near one below them does */
    mbs_answer("battle tanks", found, 3);
    T_EQ(list->count, 4u);
    T_STREQ(list->items[0].name, "Battlefield Tanks");
    T_STREQ(list->items[1].name, "Battle Tanks");
    T_STREQ(list->items[2].name, "Close matches:");
    T_STREQ(list->items[3].name, "Battle Tankz");

    mbs_answer("", names, 4); /* no search: the site's list as it is */
    T_EQ(list->count, 4u);
    T_STREQ(list->items[0].name, "Battle Ships");
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* Names listed before are known words: a search names them in place of what was mistyped. */
TEST(menu_map_browser_search, a_search_names_corrected_words) {
    static cstring_t const names[] = { "Gloamwood Skirmish", "Gloamwood Harvest" };
    menuImport_t saved = mi;
    uiMapListState_t const *list = mbs_open();
    frameDef_t *box = UI_FindChildFrame(UI_FindFrame("MapBrowser"), "PlayerNameEditBox");
    T_NOT_NULL(box);
    if (!list || !box) { mi = saved; return; }

    mbs_answer("", names, 2);
    mbs_log[0] = '\0';
    UI_SetEditValue(box, "gloamwod skrimish");
    Cmd_ExecuteString("menu_mapsite_search");
    T_STREQ(mbs_log, "mapsite_search -sort newest -players 0 -near gloamwood+skirmish -part skirmish gloamwod skrimish\n");
    mbs_log[0] = '\0';
    UI_SetEditValue(box, "gloamwood harvest"); /* spelled right: only fewer words are left to try */
    Cmd_ExecuteString("menu_mapsite_search");
    T_STREQ(mbs_log, "mapsite_search -sort newest -players 0 -part harvest gloamwood harvest\n");
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
