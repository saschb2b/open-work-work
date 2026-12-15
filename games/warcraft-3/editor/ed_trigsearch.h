/*
 * ed_trigsearch.h - searching in the Trigger Editor (ed_trigsearch.c, docs/editor/trigger-search.md): the filter
 * field above the trigger tree, and the function picker's search field and ranked list, which stand in for World
 * Editor's category drop-down and its drop-down of hundreds of functions, as UE5's searchable action menu does. Both
 * rank with the platform's Edp_FuzzyScore, as the Outliner and the Command Palette do.
 */
#ifndef ed_trigsearch_h
#define ed_trigsearch_h

#include "ed_nuklear.h"
#include "common/shared.h"

/* One function the picker may list: its name in World Editor's list ("Unit - Create Units"), its words as a trigger
 * shows them and its key in UI\TriggerData.txt; the strings are the caller's. */
typedef struct {
    cstring_t name, words, key;
} edTrigPickRow_t;

/* Whether hay holds needle, case aside: the filters' match, which hides rows, so words and not scattered letters. */
bool Ed_TrigHolds(cstring_t hay, cstring_t needle);
/* A search field in the space Ed_Put just gave, its hint muted while it is empty and idle; Nuklear's edit flags. */
nk_flags Ed_TrigSearchField(char *buf, size_t size, cstring_t hint);
/* The filter field at the top of the tree; true while it holds a name, the tree then showing what it matches. */
bool Ed_TrigFilterBox(void);
bool Ed_TrigFilterMatch(cstring_t name);
bool Ed_TrigFilterTyping(void);
void Ed_TrigFilterReset(void);

/* A picker opened: an empty field that takes the keyboard, the list scrolled to row cur (-1: its top). */
void Ed_TrigPickOpen(int32_t cur);
bool Ed_TrigPickMatches(void);
/* The field and below it the rows that match it, best first, in dialog rectangle r (Ed_Put's space). The row chosen
 * this frame (a click, Up or Down, or the best match of a changed search), -1 for none. */
int32_t Ed_TrigPickDraw(edTrigPickRow_t const *rows, uint32_t count, int32_t cur, struct nk_rect r);

#endif
