/*
 * ed_select.h - the selection (ed_select.c, docs/editor/selection.md): the set of selected doodads and units around
 * ed.sel, the pointer's part in it (a click, Shift, the rectangle, dragging the set), Select All and Delete on the set,
 * and how the viewport shows it. ed_view.c hands it the left button on the map and draws its marks; ed_ui.c's Edit
 * menu runs its commands; ed_doc.c and ed_group.c tell it when an edit changed the lists.
 */
#ifndef ed_select_h
#define ed_select_h

#include "ed_local.h"

#define ED_SEL_MIN 8.0f  // pixels; half the selection box's side at least: twice a marker's, so a small or far object's
                         // box stays findable
#define ED_SEL_LINE 2.0f // pixels; the selection box's line, a region outline's (ED_REGION_LINE)
#define ED_SEL_BOXES 512 // boxes one frame draws, 16 vertices each: with ED_MAX_MARKERS and ED_MAX_PATH_RUNS inside
                         // ED_GL_VERTICES; a larger selection keeps its circles and markers (logged once)
#define ED_SEL_SLOP 3.0f // pixels; a press that lets go within this of where it went down is a click, no rectangle
#define ED_SEL_LAYERS (LAYER_UNITS + 1) // the layers whose records the set holds: doodads and units

/* the set: ed.sel is its main object, the one a click chose last; a region or a camera is selected alone */
bool Ed_Selected(edLayer_t layer, uint32_t index);
uint32_t Ed_SelCount(void);
void Ed_SelNone(void);
void Ed_SelAdd(edPick_t pick);
void Ed_SelRemove(edPick_t pick); /* the Outliner's Ctrl on a selected row */
void Ed_SelStale(void);

/* the pointer on the map with no tool chosen (ed_view.c) */
void Ed_SelPress(SDL_Event const *e);
void Ed_SelDragTo(float x, float y);
void Ed_SelRelease(edDrag_t drag);
void Ed_DrawSelection(struct nk_command_buffer *out);
/* A placement's box drawn as its model, as a selected one's; false without a model or behind the camera. The Agent
 * panel's outline of a request waiting for review (ed_agent_review.c) draws the same box. */
bool Ed_SelBox(edLayer_t layer, uint32_t index, struct nk_rect *box);

/* the Edit menu's commands */
bool Ed_CanSelectAll(void);
void Ed_CmdSelectAll(void);
void Ed_SelDelete(void);

/* ed_view.c: the placement under a window point, index -1 for none */
edPick_t Ed_Pick(float x, float y);

#endif
