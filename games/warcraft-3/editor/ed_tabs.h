/*
 * ed_tabs.h - multi-tab WC3 map workspace built on the game-neutral editor/edp_doc.h tab manager (ed_tabs.c).
 * Preserves each open map's decoded document, undo history, camera and selection while switching between tabs.
 */
#ifndef ed_tabs_h
#define ed_tabs_h

#include "editor/edp.h"
#include "ed_local.h"

void Ed_TabsInit(void);
void Ed_TabsShutdown(void);
void Ed_TabsOnOpen(void);
void Ed_TabsSyncActive(void);
bool Ed_TabsOpenNew(cstring_t path);
uint32_t Ed_TabsCount(void);
uint32_t Ed_TabsActiveId(void);
bool Ed_TabsSwitch(uint32_t id);
void Ed_TabsCloseActive(void);
void Ed_TabsDrawBar(struct nk_context *nk, struct nk_rect bounds, bool modal_lock);

#endif
