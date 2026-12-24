/* test_menu_replay_search.c — finding a replay on the View Replay screen (menu/replay_list.c, screens/view_replay.c,
 * issue #2971): the search box finds one in any folder by map, player, race, day or folder and with a typo, a file that
 * is no replay of this version is still found by its name, the list sorts, hundreds of replays are read a few a frame,
 * and the pop-up below the list says how Automatically Save Replays names its files. */
#include <stdlib.h>
#include <string.h>
#include <time.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

#define MRS_HUNDREDS 500 // replays; what a player has after some years, the issue's own number
#define MRS_ROWS 14 // rows the list shows (view_replay.c VR_VISIBLE_ROWS)
#define MRS_A_FRAME 8 // replays read in a frame (view_replay.c VR_HEADERS_A_FRAME)

/* A replay as its header says it; two players. */
typedef struct {
    cstring_t path, map, player[2];
    uint32_t race[2], minutes;
    int day; /* of December 2026 */
} mrsReplay_t;

static mrsReplay_t const mrs_replays[] = {
    { "LastReplay", "Booty Bay", { "Anna", "Computer" }, { kPlayerRaceHuman, kPlayerRaceOrc }, 5, 15 },
    { "Autosaved/Custom/Replay_2026_12_14_2130", "Twisted Meadows", { "Anna", "Ben" },
      { kPlayerRaceHuman, kPlayerRaceUndead }, 12, 14 },
    { "Autosaved/Custom/Replay_2026_12_13_0901", "Lost Temple", { "Anna", "Cordelia" },
      { kPlayerRaceHuman, kPlayerRaceOrc }, 61, 13 },
    { "Autosaved/Multiplayer/Replay_2026_12_10_1800", "Gnoll Wood", { "|cffff0000Dirk|r", "Anna" },
      { kPlayerRaceOrc, kPlayerRaceHuman }, 33, 10 },
};
static uint32_t mrs_reads; /* headers read */
static char mrs_saves[8];  /* sv_replay_autosave */

static uint32_t mrs_list(cstring_t dir, string_t out, uint32_t size) {
    static struct { cstring_t dir; char names[80]; uint32_t count; } const folders[] = {
        { "", "Autosaved/\0LastReplay\0Old Game\0", 3 },
        { "Autosaved", "Custom/\0Multiplayer/\0", 2 },
        { "Autosaved/Custom", "Replay_2026_12_14_2130\0Replay_2026_12_13_0901\0", 2 },
        { "Autosaved/Multiplayer", "Replay_2026_12_10_1800\0", 1 },
    };
    FOR_LOOP(i, sizeof(folders) / sizeof(*folders)) {
        if (strcmp(dir, folders[i].dir)) continue;
        T_ASSERT(size >= sizeof(folders[i].names));
        memcpy(out, folders[i].names, sizeof(folders[i].names));
        return folders[i].count;
    }
    return out[0] = '\0', 0;
}

static bool mrs_read(cstring_t path, replayHeader_t *hdr) {
    mrs_reads++;
    FOR_LOOP(i, sizeof(mrs_replays) / sizeof(*mrs_replays)) {
        mrsReplay_t const *r = &mrs_replays[i];
        struct tm day = { .tm_year = 126, .tm_mon = 11, .tm_mday = r->day, .tm_hour = 12, .tm_isdst = -1 };
        if (strcmp(path, r->path)) continue;
        *hdr = (replayHeader_t){ .version = BZ_REPLAY_VERSION, .duration = r->minutes * 60000, .num_players = 2,
                                 .date = (int64_t)mktime(&day), .map = "Maps\\Played.w3m" };
        snprintf(hdr->map_name, sizeof(hdr->map_name), "%s", r->map);
        FOR_LOOP(p, 2) {
            hdr->players[p] = (replayPlayer_t){ .race = r->race[p], .team = p, .type = LOBBY_SLOT_HUMAN };
            snprintf(hdr->players[p].name, sizeof(hdr->players[p].name), "%s", r->player[p]);
        }
        return true;
    }
    return false; /* Old Game: another version's, or damaged */
}

/* MRS_HUNDREDS replays in the replays folder: "Game 000" on Map 000 ... */
static uint32_t mrs_list_hundreds(cstring_t dir, string_t out, uint32_t size) {
    uint32_t used = 0;
    T_STREQ(dir, "");
    FOR_LOOP(i, MRS_HUNDREDS) used += (uint32_t)snprintf(out + used, size - used, "Game %03u", i) + 1;
    out[used] = '\0';
    return MRS_HUNDREDS;
}

static bool mrs_read_hundreds(cstring_t path, replayHeader_t *hdr) {
    mrs_reads++;
    *hdr = (replayHeader_t){ .version = BZ_REPLAY_VERSION, .duration = 60000, .map = "Maps\\Played.w3m" };
    snprintf(hdr->map_name, sizeof(hdr->map_name), "Map %s", path + 5);
    return true;
}

static void mrs_cvar_set(cstring_t name, cstring_t value) {
    if (!strcmp(name, "sv_replay_autosave")) snprintf(mrs_saves, sizeof(mrs_saves), "%s", value);
}

static cstring_t mrs_cvar_string(cstring_t name, cstring_t fallback) {
    if (!strcmp(name, "sv_replay_autosave")) return mrs_saves;
    return strcmp(name, "ui_skip_transitions") ? fallback : "1";
}

static frameDef_t *mrs_frame(cstring_t name) { return UI_FindChildFrame(UI_FindFrame("ViewReplayScreen"), name); }

/* What a pop-up of the screen shows as its choice. */
static cstring_t mrs_title(cstring_t name) {
    frameDef_t *popup = mrs_frame(name), *title = popup ? UI_FindChildFrame(popup, popup->Popup.TitleFrame) : NULL;
    frameDef_t *label = title ? UI_FindChildFrame(title, "StandardPopupMenuTitleTextTemplate") : NULL;
    return label ? label->Text : title ? title->Text : "";
}

/* The screen opened with the engine's side as given; its list. */
static uiMapListState_t const *mrs_open(uint32_t (*list)(cstring_t, string_t, uint32_t), bool (*read)(cstring_t, replayHeader_t *)) {
    test_glue_setup();
    mi.ListReplays = list, mi.ReadReplay = read;
    mi.Cvar_String = mrs_cvar_string, mi.Cvar_Set = mrs_cvar_set;
    mrs_reads = 0;
    Cmd_ExecuteString("menu_view_replay");
    T_ASSERT(UI_GetCurrentScreen() == &viewReplayScreen);
    return mrs_frame("MapListBox")->MapListControl.State;
}

static void mrs_close(menuImport_t const *saved) {
    Cmd_ExecuteString("menu_replay_search");
    Cmd_ExecuteString("menu_replay_sort 0");
    Cmd_ExecuteString("menu_ingame");
    mi = *saved;
}

/* How many rows a drawn screen shows as selected: the blue bars behind them. */
static uint32_t mrs_bars;
static void mrs_draw_image(drawImage_t const *image) {
    color32_t const bar = Theme_ListBoxSelectionColor();
    mrs_bars += !image->texture && !memcmp(&image->color, &bar, sizeof(bar));
}
static uint32_t mrs_drawn_bars(void) {
    refExport_t *renderer = mi.GetRenderer();
    void (*const draw)(drawImage_t const *) = renderer->DrawImageEx;
    mrs_bars = 0, renderer->DrawImageEx = mrs_draw_image;
    test_glue_tick(1);
    renderer->DrawImageEx = draw;
    return mrs_bars;
}

/* Some of the German game's words. */
static cstring_t mrs_german(cstring_t key) {
    return !strcmp(key, "HUMAN") ? "Mensch" : !strcmp(key, "UNDEAD") ? "Untoter" : NULL;
}

/* Search as if typed: the path of the replay then selected, "" when that row is none. */
static cstring_t mrs_find(uiMapListState_t const *rows, cstring_t words) {
    char command[64];
    snprintf(command, sizeof(command), "menu_replay_search %s", words);
    Cmd_ExecuteString(command);
    return rows->items[rows->selected].kind == UI_MAP_ITEM_MAP ? rows->items[rows->selected].path : "";
}

TEST(menu_replay_search, finds_a_replay_in_any_folder_by_what_a_player_remembers) {
    menuImport_t saved = mi;
    cstring_t const meadows = "Autosaved/Custom/Replay_2026_12_14_2130", temple = "Autosaved/Custom/Replay_2026_12_13_0901";
    cstring_t const wood = "Autosaved/Multiplayer/Replay_2026_12_10_1800";
    uiMapListState_t const *rows = mrs_open(mrs_list, mrs_read);
    T_EQ(rows->count, 3u); /* the folder, LastReplay and the old game */

    T_STREQ(mrs_find(rows, "twisted"), meadows); /* the map */
    T_EQ(rows->count, 1u);                       /* no note: the row itself shows why it is there */
    T_STREQ(rows->items[0].name, "Replay_2026_12_14_2130\tTwisted Meadows\tAnna, Ben\t12:00");
    T_ASSERT(rows->items[0].marks[0]);           /* "Twisted" is marked in it */
    T_STREQ(mrs_find(rows, "cordelia"), temple); /* a player */
    T_STREQ(rows->items[0].name, "Replay_2026_12_13_0901\tLost Temple\tAnna, Cordelia\t1:01:00");
    T_STREQ(mrs_find(rows, "dirk"), wood);       /* one with a colour in their name */
    T_STREQ(rows->items[0].name, "Replay_2026_12_10_1800\tGnoll Wood\tDirk, Anna\t33:00");

    /* nearly right */
    T_STREQ(mrs_find(rows, "twistd medows"), meadows);
    T_STREQ(rows->items[0].name, "No replay named \"twistd medows\". Closest matches:");
    T_EQ(rows->count, 2u);
    T_STREQ(mrs_find(rows, "cordeila temple"), temple);

    /* what the row does not show: the race, the day, the folder */
    T_STREQ(mrs_find(rows, "undead"), meadows);
    T_STREQ(rows->items[0].name, "No replay named \"undead\". Found by folder, race or date:");
    T_STREQ(mrs_find(rows, "10 december"), wood);
    T_STREQ(mrs_find(rows, "multiplayer"), wood);

    /* a file that is no replay of this version has its name alone, and cannot be watched */
    T_STREQ(mrs_find(rows, "old game"), "Old Game");
    T_ASSERT(mrs_frame("OKButton")->disabled);
    T_EQ(mrs_drawn_bars(), 1u);

    T_STREQ(mrs_find(rows, "dragon"), "");
    T_EQ(rows->count, 1u);
    T_STREQ(rows->items[0].name, "No replay found.");
    T_ASSERT(mrs_frame("OKButton")->disabled);
    T_EQ(mrs_drawn_bars(), 0u); /* a note is no choice, so it was wrong to show it as the selected row */
    mrs_close(&saved);
}

/* In another language a race is found by the game's word for it and by the English one, which players everywhere use. */
TEST(menu_replay_search, a_race_is_found_in_the_games_language_and_in_english) {
    menuImport_t saved = mi;
    UI_SetStringOverride(mrs_german);
    uiMapListState_t const *rows = mrs_open(mrs_list, mrs_read);
    T_STREQ(mrs_find(rows, "untoter"), "Autosaved/Custom/Replay_2026_12_14_2130");
    T_STREQ(mrs_find(rows, "undead"), "Autosaved/Custom/Replay_2026_12_14_2130");
    T_STREQ(mrs_find(rows, "undead ben"), "Autosaved/Custom/Replay_2026_12_14_2130");
    UI_SetStringOverride(NULL);
    mrs_close(&saved);
}

/* A day is found as anyone writes it, and only that day: the 13 of the 13th also stands in the time 21:30 of the 14th's
 * file name, and one digit off is another day, not a typo. */
TEST(menu_replay_search, a_day_is_found_however_it_is_written) {
    static cstring_t const days[] = { "2026-12-13", "2026_12_13", "12-13", "13.12.2026", "13.12.", "12/13/2026", "13 december",
                                      "December 13" };
    menuImport_t saved = mi;
    uiMapListState_t const *rows = mrs_open(mrs_list, mrs_read);
    FOR_LOOP(i, sizeof(days) / sizeof(*days)) {
        T_STREQ(mrs_find(rows, days[i]), "Autosaved/Custom/Replay_2026_12_13_0901");
        T_EQ(rows->items[0].kind == UI_MAP_ITEM_NOTE ? rows->count - 1 : rows->count, 1u);
    }
    mrs_find(rows, "2026-12"); /* the month: every replay but the old game, which says no date */
    T_EQ(rows->items[rows->count - 1].kind, UI_MAP_ITEM_MAP);
    T_STREQ(mrs_find(rows, "2026-11"), "");
    mrs_close(&saved);
}

/* A found replay is watched by its name in the replays folder, and an emptied search shows the folder it is in. */
TEST(menu_replay_search, an_emptied_search_opens_the_folder_of_the_replay_found) {
    menuImport_t saved = mi;
    uiMapListState_t const *rows = mrs_open(mrs_list, mrs_read);
    mrs_find(rows, "lost temple");
    T_ASSERT(!mrs_frame("OKButton")->disabled);
    Cmd_ExecuteString("menu_replay_search");
    T_EQ(rows->count, 3u);
    T_EQ(rows->items[0].kind, UI_MAP_ITEM_PARENT);
    T_STREQ(rows->items[rows->selected].path, "Autosaved/Custom/Replay_2026_12_13_0901");
    T_STREQ(UI_EditValue(mrs_frame("ReplaySearchBox")), "");
    mrs_close(&saved);
}

/* What the box holds is searched each frame; Escape empties it, then leaves it, and only then leaves the screen. */
TEST(menu_replay_search, the_box_searches_as_the_player_types) {
    menuImport_t saved = mi;
    uiMapListState_t const *rows = mrs_open(mrs_list, mrs_read);
    frameDef_t *const box = mrs_frame("ReplaySearchBox");
    UI_SetEditFocus(box);
    UI_SetEditValue(box, "gnoll");
    test_glue_tick(16);
    T_EQ(rows->count, 1u);
    T_STREQ(rows->items[0].path, "Autosaved/Multiplayer/Replay_2026_12_10_1800");
    viewReplayScreen.key_event(27, true);
    T_STREQ(UI_EditValue(box), "");
    T_ASSERT(UI_EditHasFocus(box));
    viewReplayScreen.key_event(27, true);
    T_ASSERT(!UI_EditHasFocus(box));
    T_ASSERT(UI_GetCurrentScreen() == &viewReplayScreen);
    mrs_close(&saved);
}

TEST(menu_replay_search, sorts_by_date_map_and_length) {
    menuImport_t saved = mi;
    uiMapListState_t const *rows = mrs_open(mrs_list, mrs_read);
    T_STREQ(mrs_title("ReplaySortMenu"), "Newest First");
    mrs_find(rows, "anna");
    T_EQ(rows->count, 4u);
    T_STREQ(rows->items[0].path, "LastReplay"); /* the newest game of all folders first */
    T_STREQ(rows->items[3].path, "Autosaved/Multiplayer/Replay_2026_12_10_1800");
    Cmd_ExecuteString("menu_replay_sort 1"); /* Booty Bay, Gnoll Wood, Lost Temple, Twisted Meadows */
    T_STREQ(rows->items[1].path, "Autosaved/Multiplayer/Replay_2026_12_10_1800");
    T_STREQ(rows->items[3].path, "Autosaved/Custom/Replay_2026_12_14_2130");
    T_STREQ(rows->items[rows->selected].path, "LastReplay"); /* the selection stays on its replay */
    Cmd_ExecuteString("menu_replay_sort 2"); /* 61, 33, 12 and 5 minutes */
    T_STREQ(rows->items[0].path, "Autosaved/Custom/Replay_2026_12_13_0901");
    T_STREQ(rows->items[3].path, "LastReplay");
    T_STREQ(mrs_title("ReplaySortMenu"), "Longest First");
    /* folders stay on top, and a file that says nothing of its length at the bottom */
    Cmd_ExecuteString("menu_replay_search");
    T_EQ(rows->items[0].kind, UI_MAP_ITEM_FOLDER);
    T_STREQ(rows->items[2].path, "Old Game");
    mrs_close(&saved);
}

/* A header costs a file's opening. The screen opens with those on screen read, the rest follow a few a frame, and a
 * search says that it is not at the end yet. */
TEST(menu_replay_search, hundreds_of_replays_never_hold_the_screen_up) {
    menuImport_t saved = mi;
    uiMapListState_t const *rows = mrs_open(mrs_list_hundreds, mrs_read_hundreds);
    uint32_t before, frames = 0;
    T_EQ(rows->count, MRS_HUNDREDS);
    T_ASSERT(mrs_reads <= MRS_ROWS + 1); /* and the selected one's for the pane */
    T_STREQ(rows->items[MRS_ROWS - 1].name, "Game 013\tMap 013\t\t1:00");
    T_STREQ(rows->items[MRS_HUNDREDS - 1].name, "Game 499");
    Cmd_ExecuteString("menu_replay_search 498"); /* its name says it, before its header is read */
    T_STREQ(rows->items[0].path, "Game 498");
    Cmd_ExecuteString("menu_replay_search dragon");
    T_STREQ(rows->items[0].name, "Searching...");
    do {
        before = mrs_reads;
        test_glue_tick(16);
        T_ASSERT(mrs_reads - before <= MRS_A_FRAME);
    } while (mrs_reads != before && ++frames < MRS_HUNDREDS);
    T_ASSERT(frames <= MRS_HUNDREDS / MRS_A_FRAME + 1);
    T_STREQ(rows->items[0].name, "No replay found.");
    Cmd_ExecuteString("menu_replay_search");
    T_STREQ(rows->items[MRS_HUNDREDS - 1].name, "Game 499\tMap 499\t\t1:00");
    before = mrs_reads;
    test_glue_tick(16);
    T_EQ(mrs_reads, before); /* each was read once */
    mrs_close(&saved);
}

/* The rows learn their map and players while the player reads the list: it neither jumps nor loses the selection. */
TEST(menu_replay_search, the_list_stays_where_it_is_while_headers_come_in) {
    menuImport_t saved = mi;
    uiMapListState_t const *rows = mrs_open(mrs_list_hundreds, mrs_read_hundreds);
    uint32_t generation;
    Cmd_ExecuteString("menu_replay_select 200");
    uint32_t const scroll = rows->scroll;
    generation = rows->generation;
    FOR_LOOP(i, 5) test_glue_tick(16);
    T_EQ(rows->selected, 200u);
    T_EQ(rows->scroll, scroll);
    T_EQ(rows->generation, generation); /* a double click begun on a row still counts */
    T_STREQ(rows->items[200].name, "Game 200\tMap 200\t\t1:00"); /* what is on screen is read first */
    mrs_close(&saved);
}

/* Automatically Save Replays with its names: the pop-up shows the setting and sets it. */
TEST(menu_replay_search, the_pop_up_chooses_how_saved_replays_are_named) {
    menuImport_t saved = mi;
    snprintf(mrs_saves, sizeof(mrs_saves), "1"); /* retail's checkbox, ticked on the Gameplay page */
    mrs_open(mrs_list, mrs_read);
    T_STREQ(mrs_title("ReplaySavesMenu"), "Named by date");
    Cmd_ExecuteString("menu_replay_autosave 2");
    T_STREQ(mrs_saves, "2");
    T_STREQ(mrs_title("ReplaySavesMenu"), "Named by map and players");
    Cmd_ExecuteString("menu_replay_autosave 0");
    T_STREQ(mrs_saves, "0");
    T_STREQ(mrs_title("ReplaySavesMenu"), UI_GetString("OFF")); /* "Aus" in a German game */
    Cmd_ExecuteString("menu_replay_autosave 7"); /* no such entry */
    T_STREQ(mrs_saves, "0");
    mrs_close(&saved);
}
