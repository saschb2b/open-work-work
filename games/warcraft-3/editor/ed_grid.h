/*
 * ed_grid.h - the View menu's Grid and Camera Bounds, and the map's unplayable border in the viewport (ed_grid.c,
 * docs/editor/grid.md). ed_we.c loads it with World Editor's strings, ed_ui.c draws its rows in the View menu,
 * ed_view.c draws it under the other overlays.
 */
#ifndef ed_grid_h
#define ed_grid_h

#include "ed_local.h"

#define ED_GRID_ROWS 6 // rows the View menu gets: Grid's title, its four choices, Camera Bounds

/* The View menu's Grid choices, in World Editor's order. */
typedef enum { GRID_NONE, GRID_LARGE, GRID_MEDIUM, GRID_SMALL, GRID_COUNT } edGrid_t;

/* What the last frame drew of it, for the tests: the grid's step in world units (0 for none; coarser than the one
 * chosen when that would be too fine at this zoom), its lines, the pieces of line drawn for the grid and for the
 * rectangles, and the shaded pieces of the border. */
typedef struct {
    float step;
    uint32_t lines, segs, shades;
} edGridDrawn_t;

void Ed_LoadGrid(stbIniCache_t const *ini);
void Ed_GridMenu(void);
void Ed_SetGrid(edGrid_t size, bool bounds);
cstring_t Ed_GridName(edGrid_t size);
void Ed_GridChoose(edGrid_t size);
void Ed_DrawGrid(struct nk_command_buffer *out);
edGridDrawn_t const *Ed_GridDrawn(void);

#endif
