/*
 * ed_outliner.h - searchable Scene Outliner panel for the Left Dock (ed_outliner.c).
 * Lists every placed unit, doodad, region and camera of the active map with layer filters, live text filtering, owner
 * badges, click selection (Ctrl, Shift) that brings the Inspector forward, and double-click camera focus.
 */
#ifndef ed_outliner_h
#define ed_outliner_h

#include "editor/edp.h"
#include "ed_local.h"

#define ED_OUTLINER_QUERY 96  // bytes; live outliner search filter buffer
#define ED_OUT_MIN_ROWS 3     // rows; the fewest whole rows the list keeps: the Minimap shrinks, then folds, before
                              // the list drops below them (a list of one or two rows is a scroll for every click)

#define ED_OUT_LAST_AI -2               /* Ed_OutlinerSetFilter: the records the last AI request touched */
#define ED_OUT_AI_PILL "AI"             /* its pill beside the layers' */
#define ED_OUT_AI_NONE "No AI request has touched this map's records" /* the line over its empty list */

void Ed_OutlinerInit(void);
void Ed_OutlinerSetQuery(cstring_t query);
void Ed_OutlinerSetFilter(int32_t layer_filter); /* -1: all layers, else edLayer_t */
uint32_t Ed_OutlinerCount(void);                 /* the rows the last frame listed */
/* The panel's height with its header (as the last frame laid it out) and ED_OUT_MIN_ROWS whole rows: what the Left
 * Dock keeps for it before the Minimap (ed_miniwin.c's Ed_MiniSide). */
float Ed_OutlinerMinHeight(void);
bool Ed_OutlinerRow(uint32_t i, edPick_t *pick); /* row i's record; false past the last row */
/* A placed record's badge (a unit's owner's, "P1" or "NP", ed_names.c; "D", "R", "C") and name ("Footman (hfoo)"),
 * as its row shows them: Ctrl+K's search names placed things the same way (ed_search.c). */
void Ed_OutFormat(edLayer_t layer, uint32_t index, char tag[8], char out[96]);
void Ed_OutlinerPanelDraw(edpPanel_t *panel, struct nk_context *nk, struct nk_rect bounds);

#endif
