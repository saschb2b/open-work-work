/*
 * ed_filter.h - instant search/filter for the Doodad and Unit palettes (ed_filter.c, docs/editor/ergonomics.md).
 * Matches case-insensitively on display name or 4-char raw ID, tracks search-box keyboard focus so typing never fires
 * plain-letter editor shortcuts, and clears on map change.
 */
#ifndef ed_filter_h
#define ed_filter_h

#include "ed_local.h"

typedef enum { ED_FILTER_DOODAD, ED_FILTER_UNIT, ED_FILTER_COUNT } edFilterKind_t;

void Ed_FilterReset(void);
void Ed_FilterBeginFrame(void);
void Ed_FilterClear(edFilterKind_t kind);
bool Ed_FilterTyping(void);
bool Ed_FilterActive(edFilterKind_t kind);
void Ed_FilterBox(edFilterKind_t kind);
bool Ed_FilterMatch(edFilterKind_t kind, cstring_t name, uint32_t id);

#endif
