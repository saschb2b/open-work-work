/*
 * ed_model_view.h - a model turning in a rectangle of a window (ed_model_view.c, docs/editor/import-preview.md): the
 * Import Manager's preview of a model and the model picker's. The widget draws a marker image where the model goes;
 * ed_gl.c meets the marker in Nuklear's draw order and draws the renderer's view of the model there instead, so a
 * menu or a dialog drawn later still covers it.
 */
#ifndef ed_model_view_h
#define ed_model_view_h

#include "ed_local.h"

/* The views a frame can draw, one model each. */
typedef enum { ED_MV_IMPORT, ED_MV_PICKER, ED_MV_SLOTS } edMvSlot_t;

void Ed_ModelViewLoad(void);
/* The model at path turning in r (window pixels); false, with a line that it does not load in r, when it does not. */
bool Ed_ModelView(edMvSlot_t slot, cstring_t path, struct nk_rect r);
/* ed_gl.c: whether a draw command's texture id is a view's marker, and the view drawn in its place inside clip. */
bool Ed_ModelViewMarker(uint32_t id);
void Ed_ModelViewRender(uint32_t id, struct nk_rect clip);
/* The map's files changed or it closed (ed_assets.c): each view loads its model again when next drawn. */
void Ed_ModelViewForget(void);

#endif
