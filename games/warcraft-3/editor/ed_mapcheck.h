/*
 * ed_mapcheck.h - Map Check (ed_mapcheck.c, docs/editor/map-check.md): what keeps a melee map from being fair or
 * playable, listed in the Console, each row centring the view on its object. ed_ui.c's Advanced menu draws its row,
 * ed_control.c registers its command and its Command Palette entry.
 */
#ifndef ed_mapcheck_h
#define ed_mapcheck_h

#include "ed_local.h"
#include "ed_assetcheck.h"

#define ED_MAPCHECK_ROWS (1 + ED_ASSETCHECK_ROWS) // Advanced menu rows: Map Check, then Check Map Assets (its menu
                                                  // row and command hang off Map Check's, ed_assetcheck.c)

/* The checks run on the open map: a row in the Console for each problem, then the count; the number of problems. */
uint32_t Ed_MapCheck(void);

/* ed_ui.c: the Advanced menu's row */
void Ed_MapCheckMenu(void);
/* ed_control.c: the ed_mapcheck command and the Command Palette's entry, after World Editor's strings */
void Ed_MapCheckInit(void);
void Ed_MapCheckShutdown(void);

#endif
