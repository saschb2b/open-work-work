/*
 * map_search.c — the local map lists' search, players filter and sort (map_search.h).
 *
 * A player looking for a map remembers scraps: a word of its name, the author, that it was a tower defense, the
 * tileset, a line of its description. Every search word must be found somewhere in the map (all words, any order),
 * ignoring case and colour codes. In the name, folders, file and author a word is found anywhere, across the gaps
 * between words too, so "lost temple", "losttemple" and "LostTemple" find the same map; in the longer fields
 * (description, suggested players, tileset, size) it must start a word there, or "td" would find "light dims". A word of four letters or more that is found nowhere may still match a word of the name, folders, file
 * or author with one typo (two from eight letters on). The list shows maps found by their name first, then maps
 * found elsewhere, then maps found only with a typo; the chosen sort orders maps within each of these tiers.
 */
#include <ctype.h>
#include <stdlib.h>
#include <string.h>
#ifndef _WIN32
#include <strings.h>
#endif

#include "map_search.h"

#define MAP_SEARCH_FIELD 1200 // bytes of one normalised field; a description is at most 512, split words add spaces
#define MAP_SEARCH_TIER_SHIFT 30 // bit; MapSearch_Order keeps an id's tier above it while sorting, ids stay below
#define MAP_SEARCH_FUZZY_MIN 4 // letters; a shorter word with a typo matches too much ("tag" would find "tank")
#define MAP_SEARCH_FUZZY_TWO 8 // letters; from this length two typos are allowed, below it one

/* A field of a map in the two forms the search reads: its words, lower case and split where a name's case or a digit
 * starts one ("LostTemple2" -> "lost temple 2"), and the same letters with nothing between them, for a word typed
 * without its gaps ("losttemple"). */
typedef struct {
    char words[MAP_SEARCH_FIELD];
    char squash[MAP_SEARCH_FIELD];
} mapSearchField_t;

/* The fields of one map, the name first. The first MAP_SEARCH_FUZZY_FIELDS (the name, its folders and file, the
 * author) find a word anywhere and with typos; a description has too many words for either to mean anything there. */
enum { MSF_NAME, MSF_PATH, MSF_AUTHOR, MSF_SUGGESTED, MSF_TILESET, MSF_SIZE, MSF_DESC, MSF_COUNT };
#define MAP_SEARCH_FUZZY_FIELDS 3 // fields; MSF_NAME, MSF_PATH and MSF_AUTHOR match anywhere and take typos

/* qsort has no argument for its comparison: MapSearch_Order sets this for the one sort it runs (menu thread). */
static struct {
    mapCatalogEntry_t const *entries;
    mapSort_t sort;
} map_search_sorting;

static bool MapSearch_WordChar(unsigned char c) { return isalnum(c) || c >= 0x80; }

/* text into field: Warcraft's colour codes (|cAARRGGBB, |r) and line breaks (|n) dropped, every other character that
 * is no letter or digit a gap. Letters outside ASCII are kept as they are, so a name in UTF-8 is found as typed. */
static void MapSearch_Normalize(cstring_t text, mapSearchField_t *field) {
    size_t w = 0, s = 0;
    unsigned char prev = ' ';
    for (unsigned char const *p = (unsigned char const *)(text ? text : ""); *p; p++) {
        unsigned char c = *p;
        if (c == '|' && (p[1] == 'c' || p[1] == 'C') && strspn((char const *)p + 2, "0123456789abcdefABCDEF") >= 8) {
            p += 9;
            continue;
        }
        if (c == '|' && p[1] && strchr("rRnN", p[1])) c = ' ', p++;
        if (!MapSearch_WordChar(c)) c = ' ';
        bool const split = c != ' ' && prev != ' ' &&
                           ((islower(prev) && isupper(c)) || (isalpha(prev) && isdigit(c)) || (isdigit(prev) && isalpha(c)));
        if (w + 3 >= sizeof(field->words)) break;
        if ((split || c == ' ') && w && field->words[w - 1] != ' ') field->words[w++] = ' ';
        if (c != ' ') field->words[w++] = (char)tolower(c), field->squash[s++] = (char)tolower(c);
        prev = c;
    }
    while (w && field->words[w - 1] == ' ') w--;
    field->words[w] = '\0', field->squash[s] = '\0';
}

/* The optimal string alignment distance of a and b (insertions, deletions, changes and swaps of two neighbours, one
 * edit each), or limit + 1 once it is sure to exceed limit. Words are cut to MAP_SEARCH_WORD - 1 letters. */
uint32_t MapSearch_Distance(cstring_t a, cstring_t b, uint32_t limit) {
    uint32_t d[MAP_SEARCH_WORD][MAP_SEARCH_WORD];
    size_t const n = MIN(strlen(a), (size_t)MAP_SEARCH_WORD - 1), m = MIN(strlen(b), (size_t)MAP_SEARCH_WORD - 1);
    if ((n > m ? n - m : m - n) > limit) return limit + 1;
    FOR_LOOP(i, n + 1) d[i][0] = (uint32_t)i;
    FOR_LOOP(j, m + 1) d[0][j] = (uint32_t)j;
    for (size_t i = 1; i <= n; i++) {
        uint32_t best = UINT32_MAX;
        for (size_t j = 1; j <= m; j++) {
            uint32_t const cost = a[i - 1] != b[j - 1];
            uint32_t v = MIN(MIN(d[i - 1][j] + 1, d[i][j - 1] + 1), d[i - 1][j - 1] + cost);
            if (i > 1 && j > 1 && a[i - 1] == b[j - 2] && a[i - 2] == b[j - 1]) v = MIN(v, d[i - 2][j - 2] + 1);
            d[i][j] = v, best = MIN(best, v);
        }
        if (best > limit) return limit + 1;
    }
    return MIN(d[n][m], limit + 1);
}

/* Whether a word of field is word with a typo: the whole word ("footman" for "footmen") or its start as long as the
 * typed word ("tempe" for "temple" is found as typed; "tmeple" for "temples" is a typo of its start). */
static bool MapSearch_Typo(mapSearchField_t const *field, cstring_t word) {
    size_t const len = strlen(word);
    uint32_t const limit = len >= MAP_SEARCH_FUZZY_TWO ? 2 : 1;
    char cand[MAP_SEARCH_WORD];
    if (len < MAP_SEARCH_FUZZY_MIN) return false;
    for (cstring_t p = field->words; *p;) {
        size_t const n = strcspn(p, " ");
        snprintf(cand, sizeof(cand), "%.*s", (int)MIN(n, sizeof(cand) - 1), p);
        if (MapSearch_Distance(word, cand, limit) <= limit) return true;
        if (strlen(cand) > len && (cand[len] = '\0', MapSearch_Distance(word, cand, limit) <= limit)) return true;
        p += n, p += *p == ' ';
    }
    return false;
}

/* Whether word is in field: anywhere in a name-like field, at the start of one of its words in the others. */
static bool MapSearch_Found(mapSearchField_t const *field, uint32_t index, cstring_t word) {
    if (index < MAP_SEARCH_FUZZY_FIELDS) return strstr(field->squash, word) != NULL;
    for (cstring_t p = field->words; (p = strstr(p, word)) != NULL; p++)
        if (p == field->words || p[-1] == ' ') return true;
    return false;
}

/* The entry's fields: its name, the path below Maps without the extension (folders such as epicwar's category,
 * and the file name), author, suggested players, tileset, size and description. */
static void MapSearch_Fields(mapCatalogEntry_t const *e, mapSearchField_t *f) {
    cstring_t const path = !strncasecmp(e->item.path, "Maps\\", 5) ? e->item.path + 5 : e->item.path;
    cstring_t const dot = strrchr(path, '.');
    char stem[sizeof(e->item.path)];
    snprintf(stem, sizeof(stem), "%.*s", (int)(dot ? (size_t)(dot - path) : strlen(path)), path);
    MapSearch_Normalize(e->item.name, &f[MSF_NAME]);
    MapSearch_Normalize(stem, &f[MSF_PATH]);
    MapSearch_Normalize(e->author, &f[MSF_AUTHOR]);
    MapSearch_Normalize(e->item.suggestedPlayers, &f[MSF_SUGGESTED]);
    MapSearch_Normalize(e->item.tileset, &f[MSF_TILESET]);
    MapSearch_Normalize(e->item.mapSize, &f[MSF_SIZE]);
    MapSearch_Normalize(e->item.description, &f[MSF_DESC]);
}

/* Whether the search has a word: spaces and punctuation alone search nothing, and the list shows its folder. */
bool MapSearch_Active(cstring_t query) {
    for (unsigned char const *p = (unsigned char const *)(query ? query : ""); *p; p++)
        if (MapSearch_WordChar(*p)) return true;
    return false;
}

/* How the entry matches the search's words (map_search.c's header says how). An empty search matches every map by
 * name, so a list without one keeps the sort's order alone. */
mapMatch_t MapSearch_Match(cstring_t query, mapCatalogEntry_t const *entry) {
    static mapSearchField_t fields[MSF_COUNT]; /* 17 KB: kept off the stack; menu thread only */
    mapSearchField_t words;
    bool in_name = true, typo = false, built = false;
    MapSearch_Normalize(query, &words);
    for (char *w = words.words; *w;) {
        size_t const n = strcspn(w, " ");
        bool found = false;
        char word[MAP_SEARCH_WORD];
        snprintf(word, sizeof(word), "%.*s", (int)MIN(n, sizeof(word) - 1), w);
        w += n, w += *w == ' ';
        if (!built) MapSearch_Fields(entry, fields), built = true;
        if (MapSearch_Found(&fields[MSF_NAME], MSF_NAME, word)) continue;
        in_name = false;
        for (uint32_t i = MSF_NAME + 1; i < MSF_COUNT && !found; i++) found = MapSearch_Found(&fields[i], i, word);
        if (found) continue;
        for (uint32_t i = 0; i < MAP_SEARCH_FUZZY_FIELDS && !found; i++) found = MapSearch_Typo(&fields[i], word);
        if (!found) return MAP_MATCH_NONE;
        typo = true;
    }
    return in_name ? MAP_MATCH_NAME : typo ? MAP_MATCH_FUZZY : MAP_MATCH_TEXT;
}

/* The players filter: at least the chosen number of player slots. */
bool MapSearch_Passes(mapSearchView_t const *view, mapCatalogEntry_t const *entry) {
    return !view->players || entry->item.players >= view->players;
}

/* a before b (negative) in the sort's order; the path last, so equal maps keep one order between rebuilds. */
int MapSearch_Compare(mapSort_t sort, mapCatalogEntry_t const *a, mapCatalogEntry_t const *b) {
    int order = 0;
    switch (sort) {
        case MAP_SORT_PLAYERS: order = a->item.players == b->item.players ? 0 : a->item.players < b->item.players ? -1 : 1; break;
        case MAP_SORT_NAME: order = strcasecmp(a->item.name, b->item.name); break;
        case MAP_SORT_NEWEST: order = a->mtime == b->mtime ? 0 : a->mtime > b->mtime ? -1 : 1; break;
        case MAP_SORT_COUNT: break;
    }
    if (!order) order = strcmp(a->item.name, b->item.name); /* the original client orders names ordinally */
    return order ? order : strcmp(a->item.path, b->item.path);
}

static int MapSearch_CompareIds(void const *pa, void const *pb) {
    uint32_t const a = *(uint32_t const *)pa, b = *(uint32_t const *)pb;
    uint32_t const mask = (1u << MAP_SEARCH_TIER_SHIFT) - 1;
    if (a >> MAP_SEARCH_TIER_SHIFT != b >> MAP_SEARCH_TIER_SHIFT) return (b >> MAP_SEARCH_TIER_SHIFT) > (a >> MAP_SEARCH_TIER_SHIFT) ? 1 : -1;
    return MapSearch_Compare(map_search_sorting.sort, &map_search_sorting.entries[a & mask], &map_search_sorting.entries[b & mask]);
}

/* The list's maps that pass the filter and the search, better tiers first and the sort's order within a tier;
 * returns how many are left (also list->count). Each id carries its tier above MAP_SEARCH_TIER_SHIFT while sorting. */
uint32_t MapSearch_Order(mapSearchView_t const *view, mapSearchList_t *list) {
    uint32_t kept = 0;
    FOR_LOOP(i, list->count) {
        uint32_t const id = list->ids[i];
        mapCatalogEntry_t const *e = &list->entries[id];
        mapMatch_t const match = MapSearch_Passes(view, e) ? MapSearch_Match(view->query, e) : MAP_MATCH_NONE;
        if (match != MAP_MATCH_NONE && id < (1u << MAP_SEARCH_TIER_SHIFT))
            list->ids[kept++] = id | (uint32_t)match << MAP_SEARCH_TIER_SHIFT;
    }
    map_search_sorting.entries = list->entries, map_search_sorting.sort = view->sort;
    if (kept) /* an empty list's ids may be NULL, and qsort(NULL, 0, ...) is undefined (UBSan, #1463) */
        qsort(list->ids, kept, sizeof(*list->ids), MapSearch_CompareIds);
    FOR_LOOP(i, kept) list->ids[i] &= (1u << MAP_SEARCH_TIER_SHIFT) - 1;
    return list->count = kept;
}
