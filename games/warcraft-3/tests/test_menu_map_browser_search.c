/* test_menu_map_browser_search.c — a misspelled name in Online Maps (docs/map-browser.md, #2911): the search names
 * the corrected words for the site to try, and the list puts the maps that came back in groups of closeness to what
 * was typed, with a grey note where each group starts. client/cl_mapsite.c is faked: its commands are recorded and
 * its rows are the test's. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "../menu/map_words.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

static menuMapSite_t mbs_site;
static menuMapSiteRow_t mbs_rows[40];
static char mbs_log[1024]; /* the mapsite_* commands the screen ran */
static char mbs_drawn[4096]; /* each text drawn since it was emptied, one per line */
static refExport_t mbs_renderer;

static void mbs_status(menuMapSite_t *out) { *out = mbs_site; }
static bool mbs_row(uint32_t index, menuMapSiteRow_t *out) { return index < mbs_site.count && (*out = mbs_rows[index], true); }

static void mbs_exec(cstring_t text) {
    size_t const len = strlen(mbs_log);
    if (text && !strncmp(text, "mapsite_", 8)) snprintf(mbs_log + len, sizeof(mbs_log) - len, "%s", text);
    else if (text) Cmd_ExecuteString(text);
}

static void mbs_draw_text(drawText_t const *dt) {
    size_t const len = strlen(mbs_drawn);
    if (dt->text) snprintf(mbs_drawn + len, sizeof(mbs_drawn) - len, "%s\n", dt->text);
}
static refExport_t *mbs_get_renderer(void) { return &mbs_renderer; }

/* The browser's list box as laid out and drawn now; mbs_drawn has its texts. */
static frameDef_t *mbs_draw(void) {
    mbs_renderer = *mi.GetRenderer();
    mbs_renderer.DrawText = mbs_draw_text;
    mi.GetRenderer = mbs_get_renderer;
    mbs_drawn[0] = '\0';
    UI_DrawFrame(UI_FindFrame("MapBrowser"));
    return UI_FindChildFrame(UI_FindFrame("MapBrowser"), "MapListBox");
}

/* A click on one of the list's rows through the menu's mouse dispatch. */
static void mbs_click(frameDef_t const *box, uint32_t row) {
    uiMapListControl_t const *c = &box->MapListControl;
    rect_t r = { 0 }, scene = UI_GetSceneRect();
    size2_t const win = mi.GetRenderer()->GetWindowSize();
    T_ASSERT(UI_FrameLaidOutRect(box, &r));
    float const y = r.y + c->InsetY + ((float)row + 0.5f) * (c->RowHeight > 0.0f ? c->RowHeight : 0.019f);
    int const px = (int)((r.x + c->InsetX + 0.05f - scene.x) * (float)win.width / scene.w), py = (int)((y - scene.y) * (float)win.height / scene.h);
    M_MouseEvent(MENU_MOUSE_DOWN, px, py, 1, 0);
    M_MouseEvent(MENU_MOUSE_UP, px, py, 1, 0);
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
    T_EQ(list->count, 7u);
    T_STREQ(list->items[0].name, "No map named \"batle tnaks\". Closest matches:");
    T_STREQ(list->items[1].name, "Battle Tanks 8.75"); /* the site's order within a group */
    T_STREQ(list->items[2].name, "Battle Tanks 6.0");
    T_STREQ(list->items[3].name, "With some of the words:");
    T_STREQ(list->items[4].name, "Battle Ships");
    T_STREQ(list->items[5].name, "Other results:"); /* the site's answer, though nothing typed is near it */
    T_STREQ(list->items[6].name, "Tank Arena");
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

/* The letters that matched are gold, or white on the selected row, whose text is gold already; a map found by another
 * detail names it at the right, so nothing rests on colour alone. The description is no reason: it arrives one map at
 * a time, and the row would move once it is there. */
TEST(menu_map_browser_search, rows_show_what_matched) {
    static cstring_t const names[] = { "Battle Tanks", "Ruins of Time", "Great Battle", "Old Keep", "Silent Hill" };
    menuImport_t saved = mi;
    uiMapListState_t const *list = mbs_open();
    if (!list) { mi = saved; return; }
    mbs_answer("batle", names, 0); /* fills nothing: the rows below get more than a name first */
    mbs_answer("battle", names, 5);
    snprintf(mbs_rows[1].author, sizeof(mbs_rows[1].author), "BattleSmith");
    snprintf(mbs_rows[3].category, sizeof(mbs_rows[3].category), "Battle Arena");
    snprintf(mbs_rows[4].desc, sizeof(mbs_rows[4].desc), "A battle in the fog.");
    mbs_rows[2].on_disk = true, mbs_site.serial++;
    test_glue_tick(16);
    T_EQ(list->count, 7u);
    T_STREQ(list->items[1].name, "|cff80ff80Great Battle|r"); /* on disk */
    T_STREQ(list->items[2].name, "Found in other details:");
    T_STREQ(list->items[3].folder, "author");
    T_STREQ(list->items[4].folder, "category");
    T_STREQ(list->items[5].name, "Other results:");
    T_STREQ(list->items[6].folder, "");
    mbs_draw();
    T_NOT_NULL(strstr(mbs_drawn, "\n|cffffffffBattle|r Tanks\n")); /* selected */
    T_NOT_NULL(strstr(mbs_drawn, "\n|cff80ff80Great |cfffcd211Battle|cff80ff80|r\n")); /* green again after the mark */
    T_NOT_NULL(strstr(mbs_drawn, "\nauthor\n"));
    T_NOT_NULL(strstr(mbs_drawn, "\nRuins of Time\n"));
    Cmd_ExecuteString("menu_mapsite_select 1");
    mbs_draw();
    T_NOT_NULL(strstr(mbs_drawn, "\n|cfffcd211Battle|r Tanks\n"));
    T_NOT_NULL(strstr(mbs_drawn, "\n|cff80ff80Great |cffffffffBattle|cff80ff80|r\n"));
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* A click on a note selects nothing and starts no double click: two quick clicks on a map with one on the note between
 * are two single ones. */
TEST(menu_map_browser_search, a_click_on_a_note_does_nothing) {
    static cstring_t const names[] = { "Battle Tanks", "Battle Ships" };
    menuImport_t saved = mi;
    uiMapListState_t const *list = mbs_open();
    frameDef_t *box;
    if (!list) { mi = saved; return; }
    mbs_answer("batle tnaks", names, 2);
    T_EQ(list->count, 4u); /* a note, Battle Tanks, a note, Battle Ships */
    T_NOT_NULL(box = mbs_draw());
    mbs_log[0] = '\0';
    mbs_click(box, 3);
    T_EQ(list->selected, 3u);
    T_STREQ(mbs_log, "mapsite_select 1\n");
    mbs_click(box, 2);
    mbs_click(box, 0);
    T_EQ(list->selected, 3u);
    T_STREQ(mbs_log, "mapsite_select 1\n");
    mbs_click(box, 3);
    T_ASSERT(strstr(mbs_log, "mapsite_get") == NULL);
    mbs_click(box, 3); /* with nothing between: a double click downloads */
    T_NOT_NULL(strstr(mbs_log, "mapsite_get 1\n"));
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* More Maps adds maps to every group. The list stays where the player scrolled it, with the same map on top and the
 * same one selected, whatever came in above them. */
TEST(menu_map_browser_search, more_maps_leave_the_view_in_place) {
    static char text[40][24];
    cstring_t names[40];
    menuImport_t saved = mi;
    uiMapListState_t *list = (uiMapListState_t *)mbs_open();
    if (!list) { mi = saved; return; }
    FOR_LOOP(i, 40) {
        snprintf(text[i], sizeof(text[i]), i % 2 ? "Castle %02u" : "Castel %02u", (unsigned)i); /* every other one a typo */
        names[i] = text[i];
    }
    mbs_answer("castle", names, 20);
    T_EQ(list->count, 21u);
    T_STREQ(list->items[10].name, "Close matches:");
    Cmd_ExecuteString("menu_mapsite_select 20");
    T_STREQ(list->items[list->selected].name, "Castel 18");
    T_EQ(list->scroll, 10u); /* the note on top */
    mbs_answer("castle", names, 40);
    T_EQ(list->count, 41u);
    T_STREQ(list->items[20].name, "Close matches:");
    T_STREQ(list->items[list->selected].name, "Castel 18");
    T_EQ(list->scroll, 20u);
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

/* The near and part words of a search among these known names. */
static void mbs_words(cstring_t query, cstring_t const *names, char meant[64], char part[MAP_SEARCH_WORD]) {
    mapWords_t words;
    MapWords_Begin(&words, query);
    for (; *names; names++) MapWords_Learn(&words, *names);
    MapWords_Near(&words, meant, 64), MapWords_Part(&words, part, MAP_SEARCH_WORD);
}

/* Each typed word becomes the closest known one: as typed, then the word it starts, then one typo away, then two; of
 * equally close ones the word most names have. The site needs every word it is given, so one nothing known is near is
 * left out, as is a version. */
TEST(menu_map_browser_search, known_words_correct_a_search) {
    static cstring_t const names[] = { "Footmen Frenzy", "Footmen Wars", "Footman Wars", "DotA Allstars", "|cffff0000Battle|r Tanks 8.75",
                                       "Battle Ships", "Castle Fight", NULL };
    char meant[64], part[MAP_SEARCH_WORD];
    mapWords_t words;
    mbs_words("batle tnaks", names, meant, part);
    T_STREQ(meant, "battle+tanks");
    T_STREQ(part, "tanks"); /* in one name, battle in two */
    mbs_words("Battle Tanks", names, meant, part);
    T_STREQ(meant, ""); /* as typed already */
    T_STREQ(part, "tanks");
    mbs_words("footm", names, meant, part);
    T_STREQ(meant, "footmen"); /* the start of footmen twice and footman once */
    T_STREQ(part, "");        /* no second word to leave out */
    mbs_words("footman", names, meant, part);
    T_STREQ(meant, ""); /* a known word itself, however many have footmen */
    mbs_words("dota-alstars 6.83", names, meant, part);
    T_STREQ(meant, "dota+allstars"); /* DotA is one word to the site */
    mbs_words("castle zzyzx", names, meant, part);
    T_STREQ(meant, "castle");
    T_STREQ(part, "");
    mbs_words("gloamwood zzyzx", names, meant, part);
    T_STREQ(meant, "");
    T_STREQ(part, "gloamwood"); /* the longest when none is known */
    mbs_words("", names, meant, part);
    T_STREQ(meant, ""); T_STREQ(part, "");
    mbs_words("tdz", names, meant, part);
    T_STREQ(meant, ""); /* three letters take no typo */
    /* more words than are looked up: the rest is dropped, and the words kept stay within the option's size */
    mbs_words("castle castle castle castle castle castle castle castle castle", names, meant, part);
    T_ASSERT(strlen(meant) < sizeof(meant) && !strncmp(meant, "castle+castle+", 14));
    MapWords_Begin(&words, "castle fight");
    MapWords_Learn(&words, "Castle Fight");
    MapWords_Near(&words, meant, 8);
    T_STREQ(meant, ""); /* nothing changed */
    MapWords_Begin(&words, "casle fihgt");
    MapWords_Learn(&words, "Castle Fight");
    MapWords_Near(&words, meant, 8);
    T_STREQ(meant, "castle"); /* a word that does not fit is left out whole */
}
