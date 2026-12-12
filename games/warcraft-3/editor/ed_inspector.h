/*
 * ed_inspector.h - Live Selection Inspector and Map Overview panel in the Right Dock (ed_inspector.c).
 * Edits the selected unit, doodad, region or camera live through undoable document commands (Ed_Modify), removing
 * modal round-trips for common transform and property adjustments.
 */
#ifndef ed_inspector_h
#define ed_inspector_h

#include "editor/edp.h"
#include "ed_local.h"

#define ED_RAD2DEG (180.0f / 3.14159265f) // degrees per radian for human-friendly angle inspection
#define ED_DEG2RAD (3.14159265f / 180.0f) // radians per degree for storing unit/doodad facing

void Ed_InspectorInit(void);
void Ed_InspectorPanelDraw(edpPanel_t *panel, struct nk_context *nk, struct nk_rect bounds);
/* ed_inspect_unit.c: a placed unit's and doodad's header and sections */
void Ed_InspectUnit(struct nk_context *nk, uint32_t idx);
void Ed_InspectDoodad(struct nk_context *nk, uint32_t idx);

#endif
