/*
 * ed_minimap.h - the minimap a changed map is saved with (ed_minimap.c, docs/editor.md#minimap). ed_doc.c rebuilds it
 * before it writes a new archive; ed_main.c lets the tables go when the editor closes.
 */
#ifndef ed_minimap_h
#define ed_minimap_h

#include "games/warcraft-3/common/w3_minimap.h"

/* Rebuild war3mapMap.blp and war3map.mmp in the document from its terrain, margins and placements when an edit changed
 * war3map.w3e, war3map.w3i, war3map.doo or war3mapUnits.doo since the map was read or last saved; otherwise, or when
 * the map or the game data lacks what they are built from (logged), both stay as they are. The tables are read on the
 * first call, from the edition in use. */
void Ed_Minimap(void);
/* The tables the minimap is built from, read on the first call from the edition in use; NULL when the game data lacks
 * one (logged). New Map builds a new map's minimap with them (ed_newmap.c). */
w3MinimapTables_t *Ed_MinimapTables(void);
void Ed_FreeMinimap(void);

#endif
