/* test_menu_map_search.c — finding a map among hundreds on disk (docs/map-browser.md#finding-a-map-on-disk): the
 * search's matching from scraps of a map (map_search.c), the tiers and sorts it lists them in, the catalog's cache
 * lines and its cache (menu_map_catalog.c: a map is read from its file once, until the file changes), and the LAN
 * Create Game and Custom Game lists through their commands and search boxes. */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "../menu/map_search.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

/* A catalog entry as the scan makes it, from the fields a test sets. */
typedef struct {
    cstring_t path, name, author, desc;
    uint32_t players;
    int64_t mtime;
} mms_map_t;

static mapCatalogEntry_t mms_entry(mms_map_t m) {
    mapCatalogEntry_t e = { .mtime = m.mtime, .read = true, .item = { .players = m.players, .kind = UI_MAP_ITEM_MAP } };
    snprintf(e.item.path, sizeof(e.item.path), "%s", m.path);
    snprintf(e.item.name, sizeof(e.item.name), "%s", m.name);
    snprintf(e.author, sizeof(e.author), "%s", m.author ? m.author : "");
    snprintf(e.item.description, sizeof(e.item.description), "%s", m.desc ? m.desc : "");
    snprintf(e.item.tileset, sizeof(e.item.tileset), "Lordaeron Summer");
    snprintf(e.item.suggestedPlayers, sizeof(e.item.suggestedPlayers), "2v2");
    return e;
}

/* The words a player remembers find the map wherever they are in it: name, file, folders, author, details. */
TEST(menu_map_search, scraps_of_a_map_find_it) {
    mapCatalogEntry_t const temple = mms_entry((mms_map_t){ "Maps\\(4)LostTemple.w3m", "Lost Temple", "Blizzard Entertainment",
                                                            "Pirates once anchored their ships here." , 4, 1 });
    mapCatalogEntry_t const td = mms_entry((mms_map_t){ "Maps\\epicwar\\Tower Defense\\Element TD\\ElementTD-v5.w3x",
                                                        "|cff00ff00Element|r TD 5.0", "Karawasa", "", 8, 1 });
    mapCatalogEntry_t const ff = mms_entry((mms_map_t){ "Maps\\epicwar\\Footmen Wars\\Footmen Frenzy\\FootmenFrenzy.w3x",
                                                        "Footmen Frenzy Forever", "", "", 12, 1 });
    T_EQ(MapSearch_Match("", &temple), MAP_MATCH_NAME); /* no search lists every map */
    T_EQ(MapSearch_Match("lost temple", &temple), MAP_MATCH_NAME);
    T_EQ(MapSearch_Match("LostTemple", &temple), MAP_MATCH_NAME); /* typed without the gap */
    T_EQ(MapSearch_Match("temple LOST", &temple), MAP_MATCH_NAME); /* any order, any case */
    T_EQ(MapSearch_Match("blizzard", &temple), MAP_MATCH_TEXT);    /* the author */
    T_EQ(MapSearch_Match("pirates temple", &temple), MAP_MATCH_TEXT); /* the description */
    T_EQ(MapSearch_Match("summer 2v2", &temple), MAP_MATCH_TEXT);  /* the tileset and suggested players */
    T_EQ(MapSearch_Match("tempel", &temple), MAP_MATCH_FUZZY);     /* a typo */
    T_EQ(MapSearch_Match("lost tmeple", &temple), MAP_MATCH_FUZZY); /* two letters swapped */
    T_EQ(MapSearch_Match("dragon", &temple), MAP_MATCH_NONE);
    T_EQ(MapSearch_Match("lost dragon", &temple), MAP_MATCH_NONE); /* every word must be found */
    T_EQ(MapSearch_Match("anchorrd", &temple), MAP_MATCH_NONE);    /* no typos in a description: too many words */
    T_EQ(MapSearch_Match("anchor", &temple), MAP_MATCH_TEXT);      /* the start of a description's word */
    T_EQ(MapSearch_Match("nchored", &temple), MAP_MATCH_NONE);     /* not inside one */
    T_EQ(MapSearch_Match("theirships", &temple), MAP_MATCH_NONE);  /* nor across its gaps */
    T_EQ(MapSearch_Match("element", &td), MAP_MATCH_NAME);         /* colour codes dropped */
    T_EQ(MapSearch_Match("tower defense", &td), MAP_MATCH_TEXT);   /* epicwar's category folder */
    T_EQ(MapSearch_Match("elementtd v5", &td), MAP_MATCH_TEXT);    /* the file name */
    T_EQ(MapSearch_Match("karawasa", &td), MAP_MATCH_TEXT);
    T_EQ(MapSearch_Match("footman frenzy", &ff), MAP_MATCH_FUZZY);
    T_EQ(MapSearch_Match("fotmen wars", &ff), MAP_MATCH_FUZZY);    /* a typo in a folder */
    T_EQ(MapSearch_Match("frenz", &ff), MAP_MATCH_NAME);           /* the start of a word */
    T_EQ(MapSearch_Match("tdz", &td), MAP_MATCH_NONE);             /* three letters take no typo */
    T_ASSERT(!MapSearch_Active("  - ,"));
    T_ASSERT(MapSearch_Active(" td "));
}

/* A number is found from its first digit on, never inside another one: a version's last digits are not the version. */
TEST(menu_map_search, a_number_is_found_from_its_first_digit) {
    mapCatalogEntry_t const legion = mms_entry((mms_map_t){ "Maps\\LegionTD_v275.w3x", "Legion TD 3.41", "", "", 8, 1 });
    T_EQ(MapSearch_Match("3.41", &legion), MAP_MATCH_NAME);
    T_EQ(MapSearch_Match("legion 341", &legion), MAP_MATCH_NAME); /* typed without the point */
    T_EQ(MapSearch_Match("v275", &legion), MAP_MATCH_TEXT);
    T_EQ(MapSearch_Match("27", &legion), MAP_MATCH_TEXT);
    T_EQ(MapSearch_Match("75", &legion), MAP_MATCH_NONE);
    T_EQ(MapSearch_Match("2757", &legion), MAP_MATCH_NONE); /* a number takes no typo */
}

TEST(menu_map_search, distance_counts_edits_and_stops_past_the_limit) {
    T_EQ(MapSearch_Distance("temple", "temple", 1), 0u);
    T_EQ(MapSearch_Distance("tempel", "temple", 1), 1u); /* a swap is one edit */
    T_EQ(MapSearch_Distance("footman", "footmen", 1), 1u);
    T_EQ(MapSearch_Distance("temp", "temple", 1), 2u);   /* past the limit: limit + 1 */
    T_EQ(MapSearch_Distance("abcdefgh", "hgfedcba", 2), 3u);
}

/* Maps found by their name come first, then other matches, then typos; the sort orders each tier; the players
 * filter leaves out maps with fewer slots. */
TEST(menu_map_search, order_puts_better_matches_first_and_sorts_within_them) {
    mapCatalogEntry_t entries[] = {
        mms_entry((mms_map_t){ "Maps\\Zeta.w3m", "Zeta", "", "", 2, 300 }),
        mms_entry((mms_map_t){ "Maps\\Alpha.w3m", "Alpha", "", "", 4, 100 }),
        mms_entry((mms_map_t){ "Maps\\beta.w3m", "beta", "", "", 2, 200 }),
        mms_entry((mms_map_t){ "Maps\\Arena.w3m", "Arena", "", "A temple in the sky.", 6, 50 }),
        mms_entry((mms_map_t){ "Maps\\Lost.w3m", "Lost Temple", "", "", 4, 60 }),
        mms_entry((mms_map_t){ "Maps\\Tmple.w3m", "Tmple Wars", "", "", 8, 70 }),
    };
    uint32_t ids[6];
    mapSearchList_t list = { .entries = entries, .ids = ids };
    mapSearchView_t view = { .sort = MAP_SORT_PLAYERS };
#define MMS_ORDER(...) do { \
        uint32_t const want[] = { __VA_ARGS__ }; \
        list.count = 3; FOR_LOOP(i, 3) ids[i] = i; \
        T_EQ(MapSearch_Order(&view, &list), (uint32_t)(sizeof(want) / sizeof(*want))); \
        FOR_LOOP(i, MIN(list.count, sizeof(want) / sizeof(*want))) T_EQ(ids[i], want[i]); \
    } while (0)
    MMS_ORDER(0, 2, 1); /* fewest players, then the name ordinally: "Zeta" before "beta", as the original client */
    view.sort = MAP_SORT_NAME;
    MMS_ORDER(1, 2, 0);
    view.sort = MAP_SORT_NEWEST;
    MMS_ORDER(0, 2, 1);
    view.players = 4;
    MMS_ORDER(1);
#undef MMS_ORDER
    view = (mapSearchView_t){ .sort = MAP_SORT_NAME, .query = "temple" };
    list.count = 6;
    FOR_LOOP(i, 6) ids[i] = i;
    T_EQ(MapSearch_Order(&view, &list), 3u);
    T_EQ(ids[0], 4u); /* Lost Temple: by name */
    T_EQ(ids[1], 3u); /* Arena: by its description, though its name sorts first */
    T_EQ(ids[2], 5u); /* Tmple Wars: only with a typo */
}

/* A cache line keeps every field across tabs, line breaks and backslashes in the text; anything else is refused. */
TEST(menu_map_search, cache_lines_round_trip_and_refuse_malformed_ones) {
    mapCatalogEntry_t e = mms_entry((mms_map_t){ "Maps\\epicwar\\RPG\\Tab\\Map.w3x", "Name\twith tab", "Me\\You",
                                                 "Line one\nLine\\two\r\n\tend", 12, 1734000000 }), back;
    char line[4096], big[600];
    e.width = 160, e.height = 128, e.tileset = 'L', e.item.flags = 0x8004, e.item.strongSigned = true;
    MapCatalog_FormatLine(&e, line, sizeof(line));
    T_ASSERT(line[strlen(line) - 1] == '\n');
    T_EQ((int)(strchr(line, '\n') - line), (int)strlen(line) - 1); /* one line */
    T_ASSERT(MapCatalog_ParseLine(line, &back));
    T_STREQ(back.item.path, e.item.path);
    T_STREQ(back.item.name, e.item.name);
    T_STREQ(back.author, e.author);
    T_STREQ(back.item.suggestedPlayers, e.item.suggestedPlayers);
    T_STREQ(back.item.description, e.item.description);
    T_EQ(back.mtime, e.mtime);
    T_EQ(back.item.players, 12u);
    T_EQ(back.item.flags, 0x8004u);
    T_ASSERT(back.item.strongSigned && back.read);
    T_EQ(back.width, 160u);
    T_EQ(back.height, 128u);
    T_EQ(back.tileset, (uint8_t)'L');
    T_ASSERT(!MapCatalog_ParseLine("# Open Work Work map catalog 1 dev\n", &back));
    T_ASSERT(!MapCatalog_ParseLine("12\t1\t2\n", &back));
    T_ASSERT(!MapCatalog_ParseLine("12\t1\t2\t0\t0\t76\t1\t1\tMaps\\x.w3m\tname\n", &back)); /* text fields missing */
    T_ASSERT(!MapCatalog_ParseLine("12\t1\t2\t0\t0\t76\t1\t1\t\tname\ta\tb\tc\n", &back));  /* no path */
    memset(big, 'n', sizeof(big) - 1), big[sizeof(big) - 1] = '\0';
    snprintf(line, sizeof(line), "1\t1\t1\t0\t0\t76\t1\t1\tMaps\\x.w3m\t%s\ta\tb\tc\n", big);
    T_ASSERT(MapCatalog_ParseLine(line, &back));
    T_EQ(strlen(back.item.name), sizeof(back.item.name) - 1); /* cut to the field, nothing past it written */
    T_STREQ(back.author, "a");
}

/* The listing and file times a catalog test feeds the scan. */
static cstring_t mms_paths[8];
static int64_t mms_times[8];
static uint32_t mms_count;
static bool mms_untimed;
static int (*mms_read_mpq)(cstring_t, void **);

static int mms_list(cstring_t path, cstring_t ext, string_t out, int size) {
    int used = 0, count = 0;
    (void)path;
    FOR_LOOP(i, mms_count) {
        int const len = (int)strlen(mms_paths[i]) + 1;
        cstring_t const dot = strrchr(mms_paths[i], '.');
        if (!dot || strcmp(dot, ext) || used + len >= size) continue;
        memcpy(out + used, mms_paths[i], (size_t)len), used += len, count++;
    }
    out[used] = '\0';
    return count;
}

static bool mms_time(cstring_t path, int64_t *mtime) {
    char norm[MAX_PATHLEN];
    snprintf(norm, sizeof(norm), "%s", path);
    FOR_LOOP(i, mms_count) {
        char want[MAX_PATHLEN];
        snprintf(want, sizeof(want), "%s", mms_paths[i]);
        for (char *c = want; *c; c++) if (*c == '/') *c = '\\';
        if (!strcmp(want, norm)) return *mtime = mms_times[i], !mms_untimed;
    }
    return false;
}

/* The client's FS_ReadFile reads a file on disk when no archive has it: the catalog's cache. */
static int mms_read(cstring_t name, void **buf) {
    int const got = mms_read_mpq(name, buf);
    FILE *f;
    long len;
    if (got > 0 || !(f = fopen(name, "rb"))) return got;
    fseek(f, 0, SEEK_END), len = ftell(f), fseek(f, 0, SEEK_SET);
    *buf = malloc((size_t)len + 1);
    if (fread(*buf, 1, (size_t)len, f) != (size_t)len) len = 0;
    ((char *)*buf)[len] = '\0';
    fclose(f);
    return (int)len;
}

static void mms_setup(void) {
    test_glue_setup();
    mms_read_mpq = mi.FS_ReadFile;
    mi.FS_ReadFile = mms_read;
    mi.FS_GetFileList = mms_list;
    mi.FS_FileTime = mms_time;
    mms_untimed = false;
}

/* A map is read from its file on the first scan only; the next scans and the next start take it from the cache,
 * until its file changes. The listing is sorted and each map kept once, without sidecars or campaign maps. */
TEST(menu_map_search, the_catalog_reads_each_map_once_until_it_changes) {
    menuImport_t saved = mi;
    mapCatalogEntry_t const *e;
    mms_setup();
    mms_count = 6;
    mms_paths[0] = "Maps\\Zeta.w3m", mms_times[0] = 10;
    mms_paths[1] = "Maps\\epicwar\\RPG\\Hero Quest\\HeroQuest.w3x", mms_times[1] = 20;
    mms_paths[2] = "Maps/Alpha.w3m", mms_times[2] = 30; /* slashes as some file systems list them */
    mms_paths[3] = "Maps\\Alpha.w3m", mms_times[3] = 30; /* the same map in a second Maps folder */
    mms_paths[4] = "Maps\\._Alpha.w3m", mms_times[4] = 30; /* a macOS sidecar */
    mms_paths[5] = "Maps\\Campaign\\Human01.w3m", mms_times[5] = 30;
    MapCatalog_Scan();
    T_EQ(MapCatalog_Count(), 3u);
    T_EQ(MapCatalog_ReadCount(), 3u);
    e = MapCatalog_Entries();
    T_STREQ(e[0].item.path, "Maps\\Alpha.w3m");
    T_STREQ(e[1].item.path, "Maps\\epicwar\\RPG\\Hero Quest\\HeroQuest.w3x");
    T_STREQ(e[2].item.path, "Maps\\Zeta.w3m");
    T_STREQ(e[0].item.name, "Alpha"); /* the fixture's maps are not on disk: listed by their file names */
    T_EQ(MapCatalog_Find("maps\\zeta.W3M"), 2);
    T_EQ(MapCatalog_Find("Maps\\Gone.w3m"), -1);

    MapCatalog_Scan(); /* the window got the focus back */
    T_EQ(MapCatalog_ReadCount(), 0u);
    mms_times[0] = 11; /* Zeta saved again */
    MapCatalog_Scan();
    T_EQ(MapCatalog_ReadCount(), 1u);

    MapCatalog_Reset(); /* the next start: the cache file */
    MapCatalog_Scan();
    T_EQ(MapCatalog_Count(), 3u);
    T_EQ(MapCatalog_ReadCount(), 0u);
    T_STREQ(MapCatalog_Entries()[1].item.name, "HeroQuest");

    mms_count = 1; /* everything but Zeta deleted */
    MapCatalog_Scan();
    T_EQ(MapCatalog_Count(), 1u);
    MapCatalog_Reset();
    mms_count = 3;
    MapCatalog_Scan(); /* the cache no longer holds the deleted maps: they are read again */
    T_EQ(MapCatalog_ReadCount(), 2u);

    mms_untimed = true; /* maps inside an archive have no time: read on every scan */
    MapCatalog_Scan();
    MapCatalog_Scan();
    T_EQ(MapCatalog_ReadCount(), 3u);
    mi = saved;
}

/* The LAN Create Game list: the search lists matches from every folder, the popups filter and sort, and an emptied
 * search opens the selected map's folder. The Custom Game screen has the search box too. */
TEST(menu_map_search, the_map_lists_search_filter_and_sort) {
    menuImport_t saved = mi;
    uiMapListState_t const *list;
    frameDef_t *box;
    mms_setup();
    mms_count = 4;
    mms_paths[0] = "Maps\\Zeta.w3m", mms_times[0] = 40;
    mms_paths[1] = "Maps\\epicwar\\Tower Defense\\Element TD\\ElementTD.w3m", mms_times[1] = 10;
    mms_paths[2] = "Maps\\epicwar\\RPG\\Hero Quest\\HeroQuest.w3m", mms_times[2] = 30;
    mms_paths[3] = "Maps\\Download\\TowerWars.w3m", mms_times[3] = 20;
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &lanJoinScreen);
    list = LAN_MapListState();
    T_NOT_NULL(box = UI_FindFrame("LanMapSearchBox"));
    T_NOT_NULL(UI_FindFrame("MapFilterSortMenu"));
    T_NOT_NULL(UI_FindFrame("MapFilterPlayersMenu"));
    T_EQ(list->count, 3u); /* Download, epicwar, Zeta */

    Cmd_ExecuteString("menu_maps_search tower");
    T_EQ(list->count, 3u); /* from both folders, no folder rows, and a note between the two groups */
    T_STREQ(list->items[0].path, "Maps\\Download\\TowerWars.w3m"); /* by name before the folder's "Tower Defense" */
    T_STREQ(list->items[1].name, "Found in other details:");
    T_STREQ(list->items[2].path, "Maps\\epicwar\\Tower Defense\\Element TD\\ElementTD.w3m");
    T_STREQ(list->items[0].folder, "Download"); /* drawn beside the name: where each result is */
    T_STREQ(list->items[2].folder, "epicwar\\Tower Defense\\Element TD");
    if (box) T_STREQ(UI_EditValue(box), "tower");
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Download\\TowerWars.w3m");
    Cmd_ExecuteString("menu_lan_select 1"); /* the note is passed over, down and up */
    T_STREQ(LAN_SelectedMapPath(), "Maps\\epicwar\\Tower Defense\\Element TD\\ElementTD.w3m");
    Cmd_ExecuteString("menu_lan_select 1");
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Download\\TowerWars.w3m");
    Cmd_ExecuteString("menu_maps_search hreo"); /* a typo: the list says no name has the word */
    T_EQ(list->count, 2u);
    T_STREQ(list->items[0].name, "No map named \"hreo\". Closest matches:");
    T_STREQ(LAN_SelectedMapPath(), "Maps\\epicwar\\RPG\\Hero Quest\\HeroQuest.w3m");
    Cmd_ExecuteString("menu_lan_select 0"); /* nothing above the first map to select */
    T_STREQ(LAN_SelectedMapPath(), "Maps\\epicwar\\RPG\\Hero Quest\\HeroQuest.w3m");
    Cmd_ExecuteString("menu_maps_search nothing like it");
    T_EQ(list->count, 0u);
    T_NULL(LAN_SelectedMapPath());

    Cmd_ExecuteString("menu_maps_search hero");
    if (box) UI_SetEditValue(box, ""); /* the player empties the box */
    test_glue_tick(16);
    T_EQ(list->count, 2u); /* [..] and HeroQuest: the found map's folder */
    T_STREQ(list->items[1].folder, ""); /* a browsed folder's rows need no folder */
    T_STREQ(LAN_SelectedMapPath(), "Maps\\epicwar\\RPG\\Hero Quest\\HeroQuest.w3m");

    Cmd_ExecuteString("menu_lan_select 0");
    Cmd_ExecuteString("menu_lan_open");
    Cmd_ExecuteString("menu_lan_select 0");
    Cmd_ExecuteString("menu_lan_open");
    Cmd_ExecuteString("menu_lan_select 0");
    Cmd_ExecuteString("menu_lan_open"); /* back at Maps */
    Cmd_ExecuteString("menu_maps_search e"); /* in every map's name */
    Cmd_ExecuteString("menu_maps_sort 2"); /* Newest First */
    T_EQ(list->count, 4u);
    T_STREQ(list->items[0].path, "Maps\\Zeta.w3m");
    T_STREQ(list->items[3].path, "Maps\\epicwar\\Tower Defense\\Element TD\\ElementTD.w3m");
    Cmd_ExecuteString("menu_maps_sort 1"); /* By Name */
    T_STREQ(list->items[0].path, "Maps\\epicwar\\Tower Defense\\Element TD\\ElementTD.w3m");
    Cmd_ExecuteString("menu_maps_players 1"); /* 2+ Players: the fixture's unreadable maps have none */
    T_EQ(list->count, 0u);
    Cmd_ExecuteString("menu_maps_players 0");
    Cmd_ExecuteString("menu_maps_sort 0");
    Cmd_ExecuteString("menu_maps_search");

    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_single_player_skirmish");
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    T_NOT_NULL(box = UI_FindFrame("SkirmishMapSearchBox"));
    if (box) UI_SetEditValue(box, "zeta");
    test_glue_tick(16);
    T_EQ(LAN_MapListState()->count, 1u);
    T_STREQ(LAN_SelectedMapPath(), "Maps\\Zeta.w3m");
    if (box) UI_SetEditValue(box, "");
    test_glue_tick(16);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* A row says which part of a map has the words its name lacks, and marks the letters of the name that matched: those
 * typed, or the whole word that is a typo away. */
TEST(menu_map_search, a_match_names_its_reason_and_its_letters) {
    mapCatalogEntry_t const td = mms_entry((mms_map_t){ "Maps\\epicwar\\Tower Defense\\Element TD\\ElementTD.w3x",
                                                        "|cff00ff00Element|r TD", "Karawasa", "Build mazes.", 8, 1 });
    mapSearchText_t const site = { .part = { [MSF_NAME] = "Element TD", [MSF_CATEGORY] = "Tower Defense" } };
    uiMapListItem_t item = td.item;
    char words[32];
#define MMS_REASON(query) MapSearch_Reason(MapSearch_Entry(query, &td).parts)
    T_STREQ(MMS_REASON("element"), "");
    T_STREQ(MMS_REASON("defense"), "file");
    T_STREQ(MMS_REASON("karawasa"), "author");
    T_STREQ(MMS_REASON("karawsaa td"), "author"); /* with a typo */
    T_STREQ(MMS_REASON("2v2"), "suggested players");
    T_STREQ(MMS_REASON("summer"), "tileset");
    T_STREQ(MMS_REASON("mazes"), "description");
    T_STREQ(MMS_REASON("mazes karawasa"), "author"); /* one is enough */
#undef MMS_REASON
    T_STREQ(MapSearch_Reason(MapSearch_Text("defence", &site).parts), "category");

    MapSearch_Mark("ment td", &item, 0); /* |cff00ff00Element|r TD */
    T_EQ(item.marks[0], 0xfull << 13 | 3ull << 20);
    T_EQ(item.marks[1], 0ull);
    item.marks[0] = 0;
    MapSearch_Mark("elemnet", &item, 0);
    T_EQ(item.marks[0], 0x7full << 10);
    item = (uiMapListItem_t){ .name = "3/12\tFootmen Wars\tTheo" }; /* an Internet game's cells */
    MapSearch_Mark("theo", &item, 1);
    T_EQ(item.marks[0], 0ull);
    MapSearch_Mark("theo", &item, 2);
    T_EQ(item.marks[0], 0xfull << 18);
    MapSearch_Mark("theo", &item, 3); /* no such cell */
    T_EQ(item.marks[0], 0xfull << 18);

    /* the words as a person reads them, without the case split the matcher makes */
    MapSearch_Words("|cffff0000DotA|r  Allstars-v6.83", words, sizeof(words));
    T_STREQ(words, "dota allstars v6 83");
    MapSearch_Words("Element TD", words, 8);
    T_STREQ(words, "elemen"); /* cut to the buffer, with room for a gap and a letter */
}

/* The note above a group: the first says that no name has the words, with a long search cut to fit the narrow list. */
TEST(menu_map_search, notes_start_each_group) {
    mapSearchNotes_t notes = { .query = "footmen", .what = "game", .places = "Found by host or map file:" };
    uiMapListItem_t item;
    T_ASSERT(!MapSearch_Note(&notes, MAP_MATCH_NAME, &item));
    T_ASSERT(!MapSearch_Note(&notes, MAP_MATCH_NAME, &item));
    T_ASSERT(MapSearch_Note(&notes, MAP_MATCH_TEXT, &item));
    T_STREQ(item.name, "Found by host or map file:");
    T_EQ(item.kind, UI_MAP_ITEM_NOTE);
    T_ASSERT(!MapSearch_Note(&notes, MAP_MATCH_TEXT, &item));
    T_ASSERT(MapSearch_Note(&notes, MAP_MATCH_FUZZY, &item));
    T_STREQ(item.name, "Close matches:");
    notes = (mapSearchNotes_t){ .query = "night |red", .what = "map", .places = "" };
    T_ASSERT(MapSearch_Note(&notes, MAP_MATCH_NONE, &item));
    T_STREQ(item.name, "No map named \"night  red\". Other results:"); /* a typed '|' starts no colour code */
    T_ASSERT(!MapSearch_Note(&notes, MAP_MATCH_NONE, &item));
    notes = (mapSearchNotes_t){ .query = "the night of the l\xc3\xbcning", .what = "map", .places = "" };
    T_ASSERT(MapSearch_Note(&notes, MAP_MATCH_FUZZY, &item));
    T_STREQ(item.name, "No map named \"the night of the l...\". Closest matches:");
    notes = (mapSearchNotes_t){ .query = "a night of the l\xc3\xbcning\xc3\xbcx", .what = "map", .places = "" };
    T_ASSERT(MapSearch_Note(&notes, MAP_MATCH_FUZZY, &item));
    T_STREQ(item.name, "No map named \"a night of the l\xc3\xbc...\". Closest matches:"); /* a letter is never cut in half */
}

/* The LAN list draws a found map's marks, and before its folder the detail that has the words. */
TEST(menu_map_search, a_map_found_by_its_author_says_so) {
    menuImport_t saved = mi;
    mapCatalogEntry_t e = mms_entry((mms_map_t){ "Maps\\epicwar\\Tower Defense\\Element TD\\ElementTD.w3m", "Element TD", "Karawasa", "", 8, 10 });
    char text[4096], header[128] = "";
    uiMapListState_t const *list;
    PATHSTR path;
    FILE *f;
    mms_setup();
    mms_count = 1, mms_paths[0] = e.item.path, mms_times[0] = 10;
    MapCatalog_Reset(), MapCatalog_Scan(); /* writes a cache, whose first line this version accepts */
    mi.UserPath(MAP_CATALOG_CACHE, path, sizeof(path));
    T_NOT_NULL(f = fopen(path, "rb"));
    if (f && !fgets(header, sizeof(header), f)) header[0] = '\0';
    if (f) fclose(f);
    T_ASSERT(header[0] == '#');
    MapCatalog_FormatLine(&e, text, sizeof(text));
    T_NOT_NULL(f = fopen(path, "wb"));
    if (f) fputs(header, f), fputs(text, f), fclose(f);
    MapCatalog_Reset();
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    list = LAN_MapListState();
    Cmd_ExecuteString("menu_maps_search karawasa");
    T_EQ(list->count, 2u);
    T_STREQ(list->items[0].name, "No map named \"karawasa\". Found in other details:");
    T_STREQ(list->items[1].folder, "author - epicwar\\Tower Defense\\Element TD");
    Cmd_ExecuteString("menu_maps_search defense"); /* the folder drawn there shows it */
    T_STREQ(list->items[1].folder, "epicwar\\Tower Defense\\Element TD");
    Cmd_ExecuteString("menu_maps_search");
    remove(path), MapCatalog_Reset();
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
