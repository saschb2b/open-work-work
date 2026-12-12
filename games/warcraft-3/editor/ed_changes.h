/*
 * ed_changes.h - the map's revision and what changed at each (ed_changes.c, docs/editor/ai-changes.md), so an AI
 * working beside the user in the live bridge learns what the user did between its requests (ed_changes), refuses a
 * request made for a map that moved on (ed_expect), and names placed records by their creation numbers (#N) rather
 * than by list indices another edit shifts. ed_doc.c and ed_tabs.c report every edit, undo, redo and map switch.
 */
#ifndef ed_changes_h
#define ed_changes_h

#include "ed_local.h"

/* What moved the map to a new revision: an edit made (Ed_Push), taken back, made again, or another map in front. */
typedef enum { CHANGE_EDIT, CHANGE_UNDO, CHANGE_REDO, CHANGE_MAP, CHANGE_COUNT } edChangeAct_t;

/* The revision the open map is at: one more at every change, across maps and tabs, never back. */
uint32_t Ed_Rev(void);
/* The map is at a new revision: cmd ran forward (CHANGE_EDIT, CHANGE_REDO) or back (CHANGE_UNDO), or NULL with
 * CHANGE_MAP. Called after the edit ran, so its records are where it left them. */
void Ed_Changed(edCmd_t const *cmd, edChangeAct_t act);
/* A placed record's creation number, which World Editor gives each and keeps across saves: a unit's or doodad's
 * editorId, a region's index. Cameras have none (0). */
uint32_t Ed_RecRef(edLayer_t layer, void const *rec);
/* The creation number of the record one edit (not a group) touched, where it is once the edit ran forward or back:
 * in the list for a move, a modify, a placement made or a delete undone; in the command for a delete made or a
 * placement undone. A camera's index. */
uint32_t Ed_ChangeRef(edCmd_t const *cmd, bool forward);
/* The world rectangle (x0, y0, x1, y1) of the terrain vertices one edit (not a group) touched into rect, or grown
 * to take it in; false, rect as it was, for an edit that touched no terrain. The Agent panel frames it (ed_agent.c). */
bool Ed_ChangeArea(edCmd_t const *cmd, float rect[4], bool grow);
void Ed_ChangesInit(void);
void Ed_ChangesShutdown(void);

#endif
