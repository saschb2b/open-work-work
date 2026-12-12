/*
 * ed_outliner.h - searchable Scene Outliner panel for the Left Dock (ed_outliner.c).
 * Lists placed units, doodads, regions and cameras in the active map with layer filters, live text filtering, click
 * selection and double-click camera focus.
 */
#ifndef ed_outliner_h
#define ed_outliner_h

#include "editor/edp.h"
#include "ed_local.h"

#define ED_OUTLINER_QUERY 96  // bytes; live outliner search filter buffer
#define ED_OUTLINER_MAX 2048  // maximum matched entries indexed per filter pass

void Ed_OutlinerInit(void);
void Ed_OutlinerSetQuery(cstring_t query);
void Ed_OutlinerSetFilter(int32_t layer_filter); /* -1: all layers, else edLayer_t */
uint32_t Ed_OutlinerCount(void);
/* A placed record's badge ("U1", "D", "R", "C", "S1") and name ("Footman (hfoo)"), as its row shows them: Ctrl+K's
 * search names placed things the same way (ed_search.c). */
void Ed_OutFormat(edLayer_t layer, uint32_t index, char tag[8], char out[96]);
void Ed_OutlinerPanelDraw(edpPanel_t *panel, struct nk_context *nk, struct nk_rect bounds);

#endif
