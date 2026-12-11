/*
 * ed_inspector.h - Live Selection Inspector and Map Overview panel in the Right Dock (ed_inspector.c).
 * Edits the selected unit, doodad, region or camera live through undoable document commands (Ed_Modify), removing
 * modal round-trips for common transform and property adjustments.
 */
#ifndef ed_inspector_h
#define ed_inspector_h

#include "editor/edp.h"
#include "ed_local.h"

void Ed_InspectorInit(void);
void Ed_InspectorPanelDraw(edpPanel_t *panel, struct nk_context *nk, struct nk_rect bounds);

#endif
