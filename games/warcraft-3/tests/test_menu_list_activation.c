/* test_menu_list_activation.c — double-click and Enter activation across glue list controls (issue #2765).
 * Exercises the real mouse-event -> UI_MapListSelectRow -> command-queue -> screen-handler path for the LAN game
 * browser, Single Player saved games and profiles, Custom Campaigns, and the Map Browser, including periodic refresh
 * stability, empty-area clicks, and replaced-row protection. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "common/w3_campaign.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
refExport_t *test_get_renderer(void);

#define MLA_KEY_ENTER 13
#define MLA_KEY_ESCAPE 27
#define MLA_KEY_UP 140
#define MLA_KEY_DOWN 141

static struct {
    char log[4096];
    char last_loaded_save[64];
    char last_name_cvar[64];
    menuLanGame_t games[2];
    uint32_t game_count, joined, probes;
    menuMapSiteRow_t site_rows[2];
    menuMapSite_t site;
    int (*orig_read)(cstring_t, void **);
    cstring_t (*orig_cvar)(cstring_t, cstring_t);
    bool exec_commands;
} mla;

/* Record queued commands and optionally run menu_* commands immediately, like Cbuf_Execute between clicks. */
static void mla_exec(cstring_t text) {
    char copy[512], *line, *save = NULL;
    if (!text || !strcmp(text, "\n")) return;
    size_t const len = strlen(mla.log);
    if (len + strlen(text) + 2 < sizeof(mla.log)) {
        snprintf(mla.log + len, sizeof(mla.log) - len, "%s%s", len && mla.log[len - 1] != '\n' ? "\n" : "", text);
    }
    if (!mla.exec_commands) return;
    snprintf(copy, sizeof(copy), "%s", text);
    for (line = strtok_r(copy, "\n", &save); line; line = strtok_r(NULL, "\n", &save)) {
        if (!strncmp(line, "menu_", 5)) Cmd_ExecuteString(line);
    }
}

static void mla_cvar_set(cstring_t name, cstring_t value) {
    if (name && !strcmp(name, "name")) snprintf(mla.last_name_cvar, sizeof(mla.last_name_cvar), "%s", value ? value : "");
}

static cstring_t mla_cvar_string(cstring_t name, cstring_t fallback) {
    if (name && !strcmp(name, "name") && mla.last_name_cvar[0]) return mla.last_name_cvar;
    return mla.orig_cvar ? mla.orig_cvar(name, fallback) : fallback;
}

static void mla_lan_refresh(void) { mla.probes++; }
static uint32_t mla_lan_count(void) { return mla.game_count; }
static bool mla_lan_server(uint32_t index, menuLanGame_t *out) {
    return index < mla.game_count && (*out = mla.games[index], true);
}
static void mla_lan_connect(uint32_t index) { mla.joined = index; }

/* Click row `row` (or empty space below entries when `row >= state->count`) of a rendered MapListBox in pixels. */
static void mla_click_row(frameDef_t const *box, uint32_t row) {
    rect_t r = { 0 }, scene = UI_GetSceneRect();
    refExport_t *re = mi.GetRenderer ? mi.GetRenderer() : NULL;
    size2_t const win = re && re->GetWindowSize ? re->GetWindowSize() : MAKE(size2_t, 800, 600);
    uiMapListControl_t const *c = &box->MapListControl;
    float const row_h = c->RowHeight > 0.0f ? c->RowHeight : 0.019f;
    T_ASSERT(UI_FrameLaidOutRect(box, &r));
    float const fdf_x = r.x + c->InsetX + 0.05f;
    float const fdf_y = r.y + c->InsetY + ((float)row + 0.5f) * row_h;
    int const px = (int)((fdf_x - scene.x) * (float)win.width / scene.w);
    int const py = (int)((fdf_y - scene.y) * (float)win.height / scene.h);
    M_MouseEvent(MENU_MOUSE_DOWN, px, py, 1, 0);
    M_MouseEvent(MENU_MOUSE_UP, px, py, 1, 0);
}

static frameDef_t *mla_lan_list_box(void) {
    return UI_FindChildFrame(UI_FindChildFrame(UI_FindFrame("LocalMultiplayerJoin"), "GameListContainer"), "MapListBox");
}

static void mla_open_lan_browser(void) {
    memset(&mla, 0, sizeof(mla));
    mla.joined = UINT32_MAX;
    mla.exec_commands = true;
    test_glue_setup();
    mla.orig_cvar = mi.Cvar_String;
    mi.Cmd_ExecuteText = mla_exec;
    mi.Cvar_Set = mla_cvar_set;
    mi.Cvar_String = mla_cvar_string;
    mi.LAN_RefreshServers = mla_lan_refresh;
    mi.LAN_NumServers = mla_lan_count;
    mi.LAN_Server = mla_lan_server;
    mi.LAN_ConnectServer = mla_lan_connect;
    mla.game_count = 2;
    mla.games[0] = (menuLanGame_t){ .address = "192.0.2.10:6112", .hostname = "Alpha", .host = "HostA",
                                     .mapname = "Maps\\Melee\\TwinRivers.w3m", .maxPlayers = 2, .slots = 2, .open = 1 };
    mla.games[1] = (menuLanGame_t){ .address = "192.0.2.20:6112", .hostname = "Watch", .host = "HostB",
                                     .mapname = "Maps\\Melee\\TwinRivers.w3m", .maxPlayers = 2, .slots = 2,
                                     .observe = true, .game = "00000000000000ee" };
    Cmd_ExecuteString("menu_joinserver");
    test_glue_tick(667);
    test_glue_tick(1000);
}

TEST(menu_list_activation, lan_browser_double_click_joins_and_guards_single_and_empty_clicks) {
    menuImport_t saved = mi;
    frameDef_t *box, *dialog;

    mla_open_lan_browser();
    T_ASSERT(UI_GetCurrentScreen() == &lanJoinScreen);
    T_NOT_NULL(box = mla_lan_list_box());
    if (!box) { mi = saved; return; }
    T_STREQ(box->MapListControl.ActivateCommand, "menu_lan_join");

    /* Single click selects row 0 without joining. */
    mla_click_row(box, 0);
    T_EQ(box->MapListControl.State->selected, 0u);
    T_EQ(mla.joined, UINT32_MAX);

    /* A second click past the 500 ms window still only selects. */
    test_glue_tick(600);
    mla_click_row(box, 0);
    T_EQ(mla.joined, UINT32_MAX);

    /* Double-clicking empty space below the rows neither joins nor opens an error modal. */
    test_glue_tick(600);
    mla_click_row(box, 4);
    test_glue_tick(100);
    mla_click_row(box, 4);
    T_EQ(mla.joined, UINT32_MAX);
    dialog = UI_FindFrame("DialogWar3");
    T_ASSERT(!dialog || dialog->hidden);

    /* Clicking empty space between two fast clicks on row 0 breaks the double-click pair. */
    test_glue_tick(600);
    mla_click_row(box, 0);
    test_glue_tick(100);
    mla_click_row(box, 4);
    test_glue_tick(100);
    mla_click_row(box, 0);
    T_EQ(mla.joined, UINT32_MAX);

    /* Double-clicking row 0 within 500 ms joins the lobby. */
    test_glue_tick(150);
    mla_click_row(box, 0);
    T_EQ(mla.joined, 0u);

    /* Double-clicking an in-progress observe-eligible game joins it through the same LAN_JoinSelectedGame path. */
    mla.joined = UINT32_MAX;
    test_glue_tick(600);
    mla_click_row(box, 1);
    T_EQ(mla.joined, UINT32_MAX);
    test_glue_tick(150);
    mla_click_row(box, 1);
    T_EQ(mla.joined, 1u);

    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

TEST(menu_list_activation, lan_browser_double_click_survives_periodic_refresh_and_rejects_replaced_row) {
    menuImport_t saved = mi;
    frameDef_t *box;

    mla_open_lan_browser();
    T_NOT_NULL(box = mla_lan_list_box());
    if (!box) { mi = saved; return; }

    /* First click on row 0, then multiple refresh ticks with unchanged games (including a probe), then second click. */
    uint32_t const gen_before = box->MapListControl.State->generation;
    mla_click_row(box, 0);
    T_EQ(mla.joined, UINT32_MAX);
    test_glue_tick(100);
    test_glue_tick(100);
    T_EQ(box->MapListControl.State->generation, gen_before);
    T_EQ(box->MapListControl.State->selected, 0u);
    mla_click_row(box, 0);
    T_EQ(mla.joined, 0u);

    /* If row 0 is replaced by a different host between clicks, the second click only selects the new host. */
    mla.joined = UINT32_MAX;
    test_glue_tick(600);
    mla_click_row(box, 0);
    T_EQ(mla.joined, UINT32_MAX);
    mla.games[0] = mla.games[1];
    mla.game_count = 1;
    test_glue_tick(100);
    T_ASSERT(box->MapListControl.State->generation != gen_before);
    mla_click_row(box, 0);
    T_EQ(mla.joined, UINT32_MAX);
    T_EQ(box->MapListControl.State->selected, 0u);

    /* Direct LAN_ActivateSelectedMap in browser mode also joins the selected game. */
    LAN_ActivateSelectedMap();
    T_EQ(mla.joined, 0u);

    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* Single Player Load Saved Game mocks. */
static uint32_t mla_list_saves(string_t out, uint32_t size) {
    static char const names[] = "AlphaSave\0BetaSave\0";
    if (size < sizeof(names)) return 0;
    memcpy(out, names, sizeof(names));
    return 2;
}
static bool mla_get_save_map(cstring_t name, string_t out, uint32_t size) {
    if (strcmp(name, "AlphaSave") && strcmp(name, "BetaSave")) return false;
    snprintf(out, size, "Maps\\Melee\\TwinRivers.w3m");
    return true;
}
static void mla_load_save(cstring_t name) {
    snprintf(mla.last_loaded_save, sizeof(mla.last_loaded_save), "%s", name ? name : "");
}

TEST(menu_list_activation, single_player_saved_games_double_click_and_enter_load_save) {
    menuImport_t saved = mi;
    frameDef_t *box;

    memset(&mla, 0, sizeof(mla));
    mla.exec_commands = true;
    test_glue_setup();
    mi.Cmd_ExecuteText = mla_exec;
    mi.ListSaves = mla_list_saves;
    mi.GetSaveMap = mla_get_save_map;
    mi.LoadSavedGame = mla_load_save;
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_single_player_saved_games");
    test_glue_tick(16);

    T_NOT_NULL(box = UI_FindFrame("SavedGamesList"));
    if (!box) { mi = saved; return; }
    T_STREQ(box->MapListControl.ActivateCommand, "menu_single_player_save_load");

    /* Single-click selects row 1 without loading. */
    mla_click_row(box, 1);
    T_EQ(box->MapListControl.State->selected, 1u);
    T_STREQ(mla.last_loaded_save, "");

    /* Double-click on row 1 loads BetaSave. */
    test_glue_tick(150);
    mla_click_row(box, 1);
    T_STREQ(mla.last_loaded_save, "BetaSave");

    /* Up arrow selects row 0, Enter loads AlphaSave. */
    mla.last_loaded_save[0] = '\0';
    singlePlayerMenuScreen.key_event(MLA_KEY_UP, true);
    T_EQ(box->MapListControl.State->selected, 0u);
    singlePlayerMenuScreen.key_event(MLA_KEY_ENTER, true);
    T_STREQ(mla.last_loaded_save, "AlphaSave");

    /* Re-opening saved games bumps generation instead of resetting to 0. */
    uint32_t const gen = box->MapListControl.State->generation;
    Cmd_ExecuteString("menu_single_player_saved_games");
    T_ASSERT(box->MapListControl.State->generation > gen);

    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

static char mla_profile_dir[MAX_PATHLEN];
static void mla_user_path(cstring_t rel, string_t out, uint32_t size) {
    snprintf(out, size, "%s/%s", mla_profile_dir, rel);
}

TEST(menu_list_activation, single_player_profile_double_click_chooses_profile) {
    menuImport_t saved = mi;
    char path[MAX_PATHLEN + 32];
    FILE *f;
    frameDef_t *box;

    memset(&mla, 0, sizeof(mla));
    mla.exec_commands = true;
    snprintf(mla.last_name_cvar, sizeof(mla.last_name_cvar), "Arthas");
    snprintf(mla_profile_dir, sizeof(mla_profile_dir), "%s", Test_TempPath("mla-profiles"));
    T_EQ(Test_FreshDir(mla_profile_dir), 0);
    snprintf(path, sizeof(path), "%s/profiles.txt", mla_profile_dir);
    T_NOT_NULL(f = fopen(path, "w"));
    if (f) { fprintf(f, "Arthas\nJaina\n"); fclose(f); }

    test_glue_setup();
    mla.orig_cvar = mi.Cvar_String;
    mi.Cmd_ExecuteText = mla_exec;
    mi.Cvar_Set = mla_cvar_set;
    mi.Cvar_String = mla_cvar_string;
    mi.UserPath = mla_user_path;
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_single_player_profile");
    test_glue_tick(667);
    test_glue_tick(1000);

    T_NOT_NULL(box = UI_FindFrame("ProfileList"));
    if (!box) { mi = saved; return; }
    /* The minimal test FDF leaves ProfileListContainer unsized; give it retail's size so hit-testing lands on rows. */
    frameDef_t *container = UI_FindFrame("ProfileListContainer");
    if (container && container->Width <= 0.0f) {
        UI_SetSize(container, 0.30f, 0.11f);
        test_glue_tick(0);
    }
    T_STREQ(box->MapListControl.ActivateCommand, "menu_single_player_profile_choose");

    /* Single click selects Jaina without changing active profile. */
    mla_click_row(box, 1);
    T_EQ(box->MapListControl.State->selected, 1u);
    T_STREQ(mla.last_name_cvar, "Arthas");

    /* Double-click chooses Jaina. */
    test_glue_tick(150);
    mla_click_row(box, 1);
    T_STREQ(mla.last_name_cvar, "Jaina");

    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* Custom Campaign mocks. */
static int mla_cc_list(cstring_t path, cstring_t ext, string_t out, int size) {
    static char const names[] = "Campaigns\\One.w3n\0Campaigns\\Two.w3n\0";
    if (strcmp(path, "Campaigns") || strcmp(ext, ".w3n") || size < (int)sizeof(names)) return 0;
    memcpy(out, names, sizeof(names));
    return 2;
}
static bool mla_cc_header(cstring_t file, string_t out, uint32_t size) {
    snprintf(out, size, "%s", !strcmp(file, "Campaigns\\One.w3n") ? "Alpha Campaign" : "Beta Campaign");
    return true;
}
static int mla_cc_read(cstring_t name, void **buf) {
    w3nButton_t btn = { 1, "Ch1", "Mission", "M1.w3m" };
    w3nInfo_t info = { .version = 1, .name = "Test", .author = "A", .background = 1, .buttons = &btn };
    uint32_t sz;
    char err[128];
    if (!strstr(name, ".w3n\\")) return mla.orig_read(name, buf);
    *buf = NULL;
    if (!strstr(name, "\\war3campaign.w3f")) return -1;
    ARRAY_COUNT(info.buttons) = 1;
    return W3N_EncodeInfo(&info, (uint8_t **)buf, &sz, err, sizeof(err)) ? (int)sz : -1;
}
static handle_t mla_alloc(long size) { return calloc(1, (size_t)size); }
static void mla_free(handle_t ptr) { free(ptr); }

TEST(menu_list_activation, custom_campaign_double_click_and_enter_open_campaign) {
    menuImport_t saved = mi;
    frameDef_t *box;

    memset(&mla, 0, sizeof(mla));
    mla.exec_commands = true;
    test_glue_setup();
    mla.orig_read = mi.FS_ReadFile;
    mi.Cmd_ExecuteText = mla_exec;
    mi.Cvar_Set = mla_cvar_set;
    mi.FS_ReadFile = mla_cc_read;
    mi.FS_GetFileList = mla_cc_list;
    mi.MapHeaderName = mla_cc_header;
    mi.GetRenderer = test_get_renderer;
    mi.MemAlloc = mla_alloc;
    mi.MemFree = mla_free;

    Cmd_ExecuteString("menu_single_player_custom_campaign");
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &customCampaignScreen);
    T_NOT_NULL(box = UI_FindFrame("CustomCampaignList"));
    if (!box) { mi = saved; return; }
    T_STREQ(box->MapListControl.ActivateCommand, "menu_custom_campaign_play");

    /* Single-click selects row 1, stays on custom campaign screen. */
    mla_click_row(box, 1);
    T_EQ(box->MapListControl.State->selected, 1u);
    T_ASSERT(UI_GetCurrentScreen() == &customCampaignScreen);

    /* Double-click activates menu_custom_campaign_play. */
    test_glue_tick(150);
    mla_click_row(box, 1);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &singlePlayerMenuScreen);

    /* Reopen: generation bumped, Down selects row 1, Enter opens campaign. */
    uint32_t const prev_gen = box->MapListControl.State->generation;
    Cmd_ExecuteString("menu_single_player_custom_campaign");
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &customCampaignScreen);
    T_ASSERT(box->MapListControl.State->generation > prev_gen);
    T_NOT_NULL(customCampaignScreen.key_event);
    if (customCampaignScreen.key_event) {
        customCampaignScreen.key_event(MLA_KEY_DOWN, true);
        T_EQ(box->MapListControl.State->selected, 1u);
        customCampaignScreen.key_event(MLA_KEY_ENTER, true);
        test_glue_tick(1000);
        T_ASSERT(UI_GetCurrentScreen() == &singlePlayerMenuScreen);
    }

    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* Map Browser mocks. */
static void mla_site_status(menuMapSite_t *out) { *out = mla.site; }
static bool mla_site_row(uint32_t index, menuMapSiteRow_t *out) {
    return index < mla.site.count && (*out = mla.site_rows[index], true);
}

TEST(menu_list_activation, map_browser_double_click_activates_across_detail_refresh) {
    menuImport_t saved = mi;
    frameDef_t *box;

    memset(&mla, 0, sizeof(mla));
    mla.exec_commands = true;
    mla.site = (menuMapSite_t){ .available = true, .serial = 1, .count = 2 };
    mla.site_rows[0] = (menuMapSiteRow_t){ .id = 101, .name = "Arena", .path = "Maps\\Download\\Arena.w3x",
                                            .players = 4, .on_disk = true };
    mla.site_rows[1] = (menuMapSiteRow_t){ .id = 102, .name = "Defense", .path = "Maps\\Download\\Defense.w3x",
                                            .players = 8, .on_disk = false };
    test_glue_setup();
    mi.Cmd_ExecuteText = mla_exec;
    mi.MapSiteStatus = mla_site_status;
    mi.MapSiteRow = mla_site_row;

    Cmd_ExecuteString("menu_map_browser");
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &mapBrowserScreen);
    T_NOT_NULL(box = UI_FindChildFrame(UI_FindFrame("MapBrowser"), "MapListBox"));
    if (!box) { mi = saved; return; }
    T_STREQ(box->MapListControl.ActivateCommand, "menu_mapsite_get");

    /* Single-click row 1, then detail refresh bumps serial without changing rows -> generation stays stable. */
    uint32_t const gen = box->MapListControl.State->generation;
    mla.log[0] = '\0';
    mla_click_row(box, 1);
    T_EQ(box->MapListControl.State->selected, 1u);
    T_NULL(strstr(mla.log, "mapsite_get"));
    mla.site.serial = 2;
    mla.site_rows[1].detailed = true;
    test_glue_tick(100);
    T_EQ(box->MapListControl.State->generation, gen);

    /* Second click within 500 ms activates menu_mapsite_get -> queues mapsite_get 1. */
    mla_click_row(box, 1);
    T_NOT_NULL(strstr(mla.log, "mapsite_get 1"));

    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
