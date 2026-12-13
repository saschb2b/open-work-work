/*
 * ed_recent.h - the recent maps (ed_recent.c, docs/editor/recent-maps.md): the last maps opened or saved under a
 * name, kept in the user's config, at the foot of the File menu as World Editor has them and first in Open's list.
 */
#ifndef ed_recent_h
#define ed_recent_h

#include "ed_local.h"

#define ED_RECENT 8 // maps kept: ed_recent_0 to _7; as many as the File menu lists without growing past its items

/* At Init: the list as the user's config has it. */
void Ed_RecentLoad(void);
/* A map was opened or saved under this game path: it is the first recent map now. Always true (ed_doc.c chains it). */
bool Ed_RecentAdd(cstring_t path);
/* How many the File menu lists, for the menu's height; the rows themselves, a click opening the map. */
uint32_t Ed_RecentCount(void);
void Ed_RecentMenu(float row);
/* The i-th recent map's game path, i below Ed_RecentCount (ed_start.c's rows). */
cstring_t Ed_RecentPath(uint32_t i);
/* Open's list of count paths put in order: the recent maps as they are recent, then the maps of the user's own
 * folder, then the rest, each group as it was listed. */
void Ed_RecentOrder(PATHSTR *maps, uint32_t count);

#endif
