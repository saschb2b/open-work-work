/*
 * ed_clipterrain.h - terrain on the clipboard (ed_clipterrain.c, docs/editor/clipboard.md). ed_select.c hands it
 * the selection rectangle under the Terrain palette and draws what it holds; ed_clip.c copies, turns, previews and
 * pastes the vertices with the objects.
 */
#ifndef ed_clipterrain_h
#define ed_clipterrain_h

#include "ed_local.h"

/* ed_select.c: a selection rectangle let go (window pixels), which takes the vertices under it while the Terrain
 * palette is shown; the selection emptied; whether vertices are selected; their outline on the ground */
void Ed_ClipTerrSweep(struct nk_rect r);
void Ed_ClipTerrNone(void);
bool Ed_ClipTerrSelected(void);
void Ed_DrawTerrSelection(struct nk_command_buffer *out);

/* ed_clip.c's Copy: the vertex the copy turns and snaps about, the nearest to main (with centre, the middle of the
 * selected block), which this moves main onto (false, main as it was, without selected vertices); then the selected
 * vertices kept with that pivot */
bool Ed_ClipTerrPivot(float main[2], bool centre);
void Ed_ClipTerrCopy(float const pivot[2]);
/* the clipboard holds vertices; emptied with the rest of it; mirrored or turned as the objects are */
bool Ed_ClipTerrHas(void);
void Ed_ClipTerrClear(void);
void Ed_ClipTerrTurn(int8_t const m[4]);
/* a paste: the pointer's ground point moved onto the nearest vertex, the vertices written about it as one terrain
 * edit, and the outline where they would go */
void Ed_ClipTerrSnap(float *x, float *y);
void Ed_ClipTerrPaste(float x, float y);
void Ed_DrawTerrPasting(struct nk_command_buffer *out, float x, float y);

#endif
