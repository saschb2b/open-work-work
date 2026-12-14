/*
 * map_search.h — what the local map lists (Custom Game, LAN Create Game) know of the maps on disk and how a player
 * finds one in them: the catalog's entries, the search box's matching from scraps of a map's name, author, folder or
 * description, the players filter and the sort (docs/map-browser.md#finding-a-map-on-disk). Pure functions of their
 * arguments, so tests check them without a screen; menu_map_catalog.c fills the entries, lan_join.c lists them.
 */
#ifndef MAP_SEARCH_H
#define MAP_SEARCH_H

#include "menu_local.h"

#define MAP_SEARCH_QUERY 40 // characters of a search; the search box's MaxChars
#define MAP_SEARCH_WORD 32 // characters of one normalised word; longer words are cut, still matched as substrings

/* The order a list's maps take; folders always come first, by name. */
typedef enum {
    MAP_SORT_PLAYERS, /* fewest players first, then the name ordinally: the original client's order and the default */
    MAP_SORT_NAME,    /* the name, ignoring case */
    MAP_SORT_NEWEST,  /* the newest file first: the map downloaded or copied last */
    MAP_SORT_COUNT
} mapSort_t;

/* How well a map matches the search, best last: the list shows the better tiers first. */
typedef enum {
    MAP_MATCH_NONE,  /* a word found nowhere: the map is not listed */
    MAP_MATCH_FUZZY, /* every word found, some only with a typo's difference ("tempel" for "Temple") */
    MAP_MATCH_TEXT,  /* every word found as typed in its name, author, folders, file name, details or description */
    MAP_MATCH_NAME,  /* every word found as typed in its name */
} mapMatch_t;

/* The player's choices, owned by lan_join.c (the lists share one). */
typedef struct {
    char query[MAP_SEARCH_QUERY + 1]; /* "" lists the browsed folder; words list matching maps from every folder */
    mapSort_t sort;
    uint32_t players;                 /* at least this many player slots; 0 for any */
} mapSearchView_t;

/* One map on disk as the catalog keeps it (menu_map_catalog.c): the row the lists show, plus what only the search,
 * the sort and the catalog's cache need. */
typedef struct {
    uiMapListItem_t item;   /* path, name, description, players... as LAN_ParseMapInfo read them */
    char author[64];        /* the W3I's author, resolved */
    int64_t mtime;          /* the file's modification time: keys the cache, MAP_SORT_NEWEST sorts by it */
    uint32_t width, height; /* the playable area in cells, for item.mapSize */
    uint8_t tileset;        /* the W3I's main ground letter, for item.tileset */
    bool read;              /* its W3I was read; false: an unreadable map, listed by its file name */
} mapCatalogEntry_t;

/* Catalog entries by index, which MapSearch_Order filters and orders in place. */
typedef struct {
    mapCatalogEntry_t const *entries;
    uint32_t *ids;  /* indices into entries */
    uint32_t count; /* of ids */
} mapSearchList_t;

bool MapSearch_Active(cstring_t query);
mapMatch_t MapSearch_Match(cstring_t query, mapCatalogEntry_t const *entry);
bool MapSearch_Passes(mapSearchView_t const *view, mapCatalogEntry_t const *entry);
int MapSearch_Compare(mapSort_t sort, mapCatalogEntry_t const *a, mapCatalogEntry_t const *b);
uint32_t MapSearch_Order(mapSearchView_t const *view, mapSearchList_t *list);
uint32_t MapSearch_Distance(cstring_t a, cstring_t b, uint32_t limit);

mapSearchView_t const *LAN_MapView(void); /* screens/lan_join.c: the view both map lists share */

/* menu_map_catalog.c: every map below the Maps folders the game reads, each file's W3I read once and kept in the
 * user folder's MAP_CATALOG_CACHE until the file changes. */
#define MAP_CATALOG_CACHE "cache/maplist.txt" // below the user folder; one line per map (MapCatalog_FormatLine)

void MapCatalog_Scan(void);
uint32_t MapCatalog_Count(void);
mapCatalogEntry_t const *MapCatalog_Entries(void);
int32_t MapCatalog_Find(cstring_t path);
uint32_t MapCatalog_ReadCount(void);
bool MapCatalog_ReadMap(mapCatalogEntry_t *entry);
void MapCatalog_FormatLine(mapCatalogEntry_t const *entry, string_t out, size_t size);
bool MapCatalog_ParseLine(cstring_t line, mapCatalogEntry_t *out);
void MapCatalog_Reset(void);

#endif
