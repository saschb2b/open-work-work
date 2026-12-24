/*
 * replay_list.h — every replay below <home>/replays, for the View Replay screen (docs/replay-list.md): what its header
 * says, how it answers a search, its place in the sort and its row. The engine lists and reads the files
 * (mi.ListReplays, mi.ReadReplay). Names cost one look at each folder, so all of them are taken at once; a header costs
 * a file, so the screen asks for a few a frame (ReplayList_Read) and hundreds never hold it up.
 */
#ifndef REPLAY_LIST_H
#define REPLAY_LIST_H

#include "map_search.h"

/* The order of the replays in a folder, or of those a search found. */
typedef enum {
    REPLAY_SORT_NEWEST,  /* the newest file first, as listed; replays from several folders by the time they began */
    REPLAY_SORT_MAP,     /* the map's name, ignoring case */
    REPLAY_SORT_LONGEST, /* the longest game first */
    REPLAY_SORT_COUNT
} replaySort_t;

/* What the list shows. Owned by the screen (screens/view_replay.c). */
typedef struct {
    char query[MAP_SEARCH_QUERY + 1]; /* "" lists dir; words list what matches from every folder */
    replaySort_t sort;
    PATHSTR dir;                      /* a folder below the replays folder: "" or "Autosaved/Custom" */
} replayListView_t;

void ReplayList_Scan(void);
void ReplayList_Rows(replayListView_t const *view, uiMapListState_t *list);
uint32_t ReplayList_Read(uiMapListState_t const *list, uint32_t rows, uint32_t most);
cstring_t ReplayList_Race(uint32_t race);
void ReplayList_Length(uint32_t msec, string_t out, size_t size);

#endif
