/*
 * replay_list.c — every replay below <home>/replays for the View Replay screen (replay_list.h).
 *
 * 1.29.2 names a saved replay by the minute it was saved, and its list shows that name alone, so after some weeks
 * nobody finds the game they look for. This list says beside the name which map it was, who played and how long, and
 * finds a replay in any folder by each of them, by the folder, the races and the day (#2971). The words are matched as
 * in the map lists (map_search.c).
 */
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#ifndef _WIN32
#include <strings.h>
#endif

#include "replay_list.h"

#define REPLAY_LIST_MAX 4096 // replays and folders; about 3 MB of entries, years of play; more are left out and logged
#define REPLAY_LIST_DEPTH 8 // folders one inside the other; a link to a folder above itself would never end
#define REPLAY_LIST_NAMES (256 * 1024) // bytes; one folder's names, REPLAY_LIST_MAX of them at 64 bytes each
#define REPLAY_CELL_NAME 48 // bytes of a file's name in its row; the four cells fit uiMapListItem_t.name
#define REPLAY_CELL_TEXT 32 // bytes of a map's name and of the players in the row; more than the columns show

/* One replay or folder, and what the list keeps of a replay's header. */
typedef struct {
    PATHSTR path;      /* below the replays folder, without its extension: "Autosaved/Custom/Replay_2026_12_13_0901" */
    uint32_t name;     /* the byte of path its name starts at; its folder is before that */
    bool folder;
    bool read;         /* its header was looked at */
    bool readable;     /* and says the rest; a damaged file and another version's have their name alone */
    uint32_t length;   /* ms of game */
    int64_t played;    /* seconds since the epoch: when the game began */
    char map[64];      /* the map's name */
    char players[192]; /* the players' names, people before computers */
    char races[160];   /* the races they played, in the game's language and in English */
    char date[48];     /* the day as a search may have it (replay_query): "20261214 14122026 12142026 14 December 2026" */
    mapMatch_t match;  /* how close it is to the search of ReplayList_Rows */
} replayFile_t;

/* The files in the order found: each folder's own stand together, folders by name first, then the newest replay
 * first. `shown` is what each row of the list was made from, UINT32_MAX for a row that is no file. */
static struct {
    replayFile_t *files;
    uint32_t count, size;
    uint32_t next;     /* the files before this one were read */
    bool full;         /* the rest was left out and logged */
    bool search;       /* ReplayList_Rows' view, for its qsort, which has no argument for it */
    replaySort_t sort;
    uint32_t shown[UI_MAX_MAP_LIST_ITEMS];
} rl;

static cstring_t const replay_races[] = { "RANDOM", "HUMAN", "ORC", "UNDEAD", "NIGHT_ELF" }; /* by playerRace_t */

static cstring_t replay_race_key(uint32_t race) { return replay_races[race < sizeof(replay_races) / sizeof(*replay_races) ? race : 0]; }

cstring_t ReplayList_Race(uint32_t race) { return UI_GetString(replay_race_key(race)); }

void ReplayList_Length(uint32_t msec, string_t out, size_t size) {
    uint32_t const s = msec / 1000;
    if (s >= 3600) snprintf(out, size, "%u:%02u:%02u", s / 3600, s / 60 % 60, s % 60);
    else snprintf(out, size, "%u:%02u", s / 60, s % 60);
}

/* text without colour codes, tabs and line breaks, cut between two letters when it does not fit. */
static void replay_plain(cstring_t text, string_t out, size_t size) {
    size_t n = 0;
    while (*text && n + 1 < size) {
        bool const code = *text == '|' && text[1] != '\0';
        if (code && strchr("cC", text[1]) && strspn(text + 2, "0123456789abcdefABCDEF") >= 8) text += 10;
        else if (code && strchr("rRnN", text[1])) text += 2;
        else out[n++] = (unsigned char)*text < ' ' ? ' ' : *text, text++;
    }
    if (((unsigned char)*text & 0xc0) == 0x80) { /* the cut is inside a UTF-8 letter: drop its first bytes */
        while (n && ((unsigned char)out[n - 1] & 0xc0) == 0x80) n--;
        if (n) n--;
    }
    out[n] = '\0';
}

/* ---- The files ---- */

/* Room for one more file, NULL with REPLAY_LIST_MAX of them. */
static replayFile_t *replay_add(void) {
    if (rl.count == REPLAY_LIST_MAX) {
        if (!rl.full) mi.Printf("View Replay: more than %u replays and folders, the rest is not listed\n", REPLAY_LIST_MAX);
        rl.full = true;
        return NULL;
    }
    if (rl.count == rl.size) {
        uint32_t const size = rl.size ? rl.size * 2 : 64;
        replayFile_t *files = mi.MemAlloc((long)(size * sizeof(*files)));
        if (rl.files) memcpy(files, rl.files, rl.count * sizeof(*files)), mi.MemFree(rl.files);
        rl.files = files, rl.size = size;
    }
    memset(&rl.files[rl.count], 0, sizeof(*rl.files));
    return &rl.files[rl.count++];
}

static void replay_scan(cstring_t dir, string_t names) {
    names[0] = '\0';
    mi.ListReplays(dir, names, REPLAY_LIST_NAMES);
    for (cstring_t name = names; *name; name += strlen(name) + 1) {
        size_t const len = strlen(name);
        bool const folder = name[len - 1] == '/';
        replayFile_t *file = replay_add();
        if (!file) return;
        file->folder = folder, file->name = *dir ? (uint32_t)strlen(dir) + 1 : 0;
        int const fit = snprintf(file->path, sizeof(file->path), "%s%s%.*s", dir, *dir ? "/" : "", (int)(len - folder), name);
        if (fit < (int)sizeof(file->path) && !strchr(name, '"')) continue; /* `replay "<path>"` must hold it */
        mi.Printf("View Replay: cannot list %s/%s: its name is too long or has a quotation mark\n", dir, name);
        rl.count--;
    }
}

static uint32_t replay_depth(cstring_t path) {
    uint32_t depth = 1;
    while (*path) depth += *path++ == '/';
    return depth;
}

/* The names of every replay and folder, their headers unread. */
void ReplayList_Scan(void) {
    string_t const names = mi.MemAlloc(REPLAY_LIST_NAMES);
    PATHSTR dir;
    rl.count = rl.next = 0, rl.full = false;
    replay_scan("", names);
    for (uint32_t i = 0; i < rl.count; i++) { /* a folder's own files are added behind the others */
        if (!rl.files[i].folder || replay_depth(rl.files[i].path) >= REPLAY_LIST_DEPTH) continue;
        snprintf(dir, sizeof(dir), "%s", rl.files[i].path);
        replay_scan(dir, names);
    }
    mi.MemFree(names);
}

static void replay_append(string_t out, size_t size, cstring_t gap, cstring_t text) {
    size_t const used = strlen(out);
    snprintf(out + used, size - used, "%s%s", used ? gap : "", text);
}

/* A race once, by the game's word and by the English one, whose GlobalStrings key reads as it does: "undead" found no
 * game of the "Untote" in a German game, although players everywhere call the races by the English words. */
static void replay_add_race(replayFile_t *file, uint32_t race) {
    cstring_t const word = ReplayList_Race(race), key = replay_race_key(race);
    if (!strstr(file->races, key)) replay_append(file->races, sizeof(file->races), " ", key);
    if (!strstr(file->races, word)) replay_append(file->races, sizeof(file->races), " ", word);
}

/* What the list keeps of a replay's header. The game's date is the player's own day; localtime() has no answer for one
 * billions of years away, as a damaged file may hold. */
static void replay_read(replayFile_t *file) {
    static replayHeader_t hdr; /* 5 KB: kept off the stack */
    file->read = true;
    if (!(file->readable = mi.ReadReplay(file->path, &hdr))) return;
    time_t const played = (time_t)hdr.date;
    struct tm const *const day = localtime(&played);
    char text[sizeof(hdr.map)];
    file->length = hdr.duration, file->played = day ? hdr.date : 0;
    if (day) strftime(file->date, sizeof(file->date), "%Y%m%d %d%m%Y %m%d%Y %d %B %Y", day);
    Replay_MapName(&hdr, text, sizeof(text));
    replay_plain(text, file->map, sizeof(file->map));
    file->players[0] = file->races[0] = '\0';
    FOR_LOOP(computers, 2) FOR_LOOP(i, MIN(hdr.num_players, BZ_REPLAY_MAX_PLAYERS)) {
        replayPlayer_t const *pl = &hdr.players[i];
        if ((pl->type == LOBBY_SLOT_COMPUTER) != (computers == 1)) continue;
        replay_plain(pl->name, text, sizeof(pl->name));
        replay_append(file->players, sizeof(file->players), ", ", text);
        replay_add_race(file, pl->race);
    }
}

/* Reads up to `most` headers: those of the `rows` rows on screen first, then the others in turn. Returns how many. */
uint32_t ReplayList_Read(uiMapListState_t const *list, uint32_t rows, uint32_t most) {
    uint32_t read = 0;
    for (uint32_t i = list->scroll; i < MIN(list->count, list->scroll + rows) && read < most; i++) {
        replayFile_t *file = rl.shown[i] < rl.count ? &rl.files[rl.shown[i]] : NULL;
        if (file && !file->folder && !file->read) replay_read(file), read++;
    }
    for (; rl.next < rl.count; rl.next++) { /* on past what needs no reading, so the end is known with the last header */
        replayFile_t *file = &rl.files[rl.next];
        if (file->folder || file->read) continue;
        if (read == most) break;
        replay_read(file), read++;
    }
    return read;
}

/* ---- The rows ---- */

/* The search with a date in figures as one word: "2026-12-14" was three numbers, which every game of that December had
 * somewhere. Whole or in part it now starts one of the forms replayFile_t.date has, and 1.29.2's own
 * "Replay_2026_12_14_2130" has its letters in that order too. */
static void replay_query(cstring_t typed, string_t out, size_t size) {
    size_t n = 0;
    for (cstring_t p = typed; *p && n + 1 < size; p++) {
        bool const within = p > typed && isdigit((unsigned char)p[-1]) && isdigit((unsigned char)p[1]);
        if (!within || !strchr("-./_:", *p)) out[n++] = *p;
    }
    out[n] = '\0';
}

/* How close a replay is to the search. What its row shows (name, map, players) counts as its name, so a row found by it
 * needs no note that says why it is there. */
static mapMatch_t replay_match(cstring_t query, replayFile_t const *file) {
    char shown[sizeof(file->path) + sizeof(file->map) + sizeof(file->players)];
    PATHSTR dir;
    mapSearchText_t const text = { .part = {
        [MSF_NAME] = shown,
        [MSF_PATH] = dir,
        [MSF_CATEGORY] = file->races,
        [MSF_DESC] = file->date,
    } };
    snprintf(shown, sizeof(shown), "%s %s %s", file->path + file->name, file->map, file->players);
    snprintf(dir, sizeof(dir), "%.*s", (int)file->name, file->path);
    return MapSearch_Text(query, &text).match;
}

/* Folders first, by name. Then the closest matches, and the sort's order among equally close ones. A replay whose
 * header says nothing of what is sorted by stands last. */
static int replay_compare(void const *pa, void const *pb) {
    uint32_t const ia = *(uint32_t const *)pa, ib = *(uint32_t const *)pb;
    replayFile_t const *a = &rl.files[ia], *b = &rl.files[ib];
    bool const listed = a->folder || (rl.sort == REPLAY_SORT_NEWEST && !rl.search); /* as they were found */
    int order = 0;
    if (a->folder != b->folder) return a->folder ? -1 : 1;
    if (a->match != b->match) return a->match > b->match ? -1 : 1;
    if (!listed && a->readable != b->readable) return a->readable ? -1 : 1;
    if (!listed) switch (rl.sort) {
        case REPLAY_SORT_NEWEST: order = (a->played < b->played) - (a->played > b->played); break;
        case REPLAY_SORT_MAP: order = strcasecmp(a->map, b->map); break;
        case REPLAY_SORT_LONGEST: order = (a->length < b->length) - (a->length > b->length); break;
        case REPLAY_SORT_COUNT: break;
    }
    return order ? order : (ia > ib) - (ia < ib);
}

/* The file's row: its name, map, players and length for the list's four columns, the search's words marked. */
static void replay_row(cstring_t query, replayFile_t const *file, uiMapListItem_t *item) {
    char name[REPLAY_CELL_NAME], map[REPLAY_CELL_TEXT], players[REPLAY_CELL_TEXT], length[16];
    memset(item, 0, sizeof(*item));
    item->kind = file->folder ? UI_MAP_ITEM_FOLDER : UI_MAP_ITEM_MAP; /* retail's map icon, with no player count */
    snprintf(item->path, sizeof(item->path), "%s", file->path);
    if (file->readable) {
        replay_plain(file->path + file->name, name, sizeof(name));
        replay_plain(file->map, map, sizeof(map)), replay_plain(file->players, players, sizeof(players));
        ReplayList_Length(file->length, length, sizeof(length));
        snprintf(item->name, sizeof(item->name), "%s\t%s\t%s\t%s", name, map, players, length);
    } else replay_plain(file->path + file->name, item->name, sizeof(item->name));
    if (rl.search) FOR_LOOP(cell, 3) MapSearch_Mark(query, item, cell);
}

/* Row `at` from file `id`. True when another file stood there: remembered clicks go stale then, not while a row only
 * learns its map and players. */
static bool replay_put(uiMapListState_t *list, uint32_t at, uiMapListItem_t const *item, uint32_t id) {
    bool const moved = at >= list->count || list->items[at].kind != item->kind || strcmp(list->items[at].path, item->path);
    UI_SetMapListRow(list, at, item);
    rl.shown[at] = id;
    return moved;
}

/* The files of view's folder, "(up one level)" first in one below the replays folder, or what its search found in all
 * of them, into the list. The selection and the scroll are the caller's. */
void ReplayList_Rows(replayListView_t const *view, uiMapListState_t *list) {
    uint32_t *const ids = rl.count ? mi.MemAlloc((long)(rl.count * sizeof(*ids))) : NULL;
    uint32_t const dir = view->dir[0] ? (uint32_t)strlen(view->dir) + 1 : 0;
    mapSearchNotes_t notes = { .query = view->query, .what = "replay", .places = "Found by folder, race or date:" };
    uiMapListItem_t item = { .kind = UI_MAP_ITEM_PARENT };
    uint32_t found = 0, rows = 0;
    bool moved = false;
    char query[sizeof(view->query)];
    replay_query(view->query, query, sizeof(query));
    rl.search = MapSearch_Active(query), rl.sort = view->sort;
    FOR_LOOP(i, rl.count) {
        replayFile_t *file = &rl.files[i];
        file->match = rl.search ? replay_match(query, file) : MAP_MATCH_NAME;
        if (rl.search ? !file->folder && file->match > MAP_MATCH_PART
                      : file->name == dir && !strncmp(file->path, view->dir, dir ? dir - 1 : 0))
            ids[found++] = i;
    }
    if (found) qsort(ids, found, sizeof(*ids), replay_compare);
    if (!rl.search && dir) {
        snprintf(item.name, sizeof(item.name), "%s", UI_GetString("UP_ONE_LEVEL"));
        moved |= replay_put(list, rows++, &item, UINT32_MAX);
    }
    for (uint32_t i = 0; i < found && rows + 1 < UI_MAX_MAP_LIST_ITEMS; i++) { /* room for a note too */
        if (rl.search && MapSearch_Note(&notes, rl.files[ids[i]].match, &item))
            moved |= replay_put(list, rows++, &item, UINT32_MAX);
        replay_row(query, &rl.files[ids[i]], &item);
        moved |= replay_put(list, rows++, &item, ids[i]);
    }
    if (rl.search && !found) {
        item = (uiMapListItem_t){ .kind = UI_MAP_ITEM_NOTE };
        snprintf(item.name, sizeof(item.name), "%s", rl.next < rl.count ? "Searching..." : "No replay found.");
        moved |= replay_put(list, rows++, &item, UINT32_MAX);
    }
    if (ids) mi.MemFree(ids);
    if (moved || rows != list->count) list->generation++;
    list->count = rows;
}
