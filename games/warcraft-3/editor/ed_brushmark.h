/*
 * ed_brushmark.h - what the viewport shows of a terrain brush (ed_brushmark.c, docs/editor/terrain.md): the outline of
 * the ground it would change under the pointer, and a line on the status bar when a stroke ended without changing
 * anything. ed_terrain.c gives it the brush's rows and tells it how a stroke ended; ed_view.c draws the outline.
 */
#ifndef ed_brushmark_h
#define ed_brushmark_h

#include "ed_local.h"

#define ED_OUTLINE_PTS (4 * ED_MAX_BRUSH) // corners the outline of the widest brush has: four for each of its rows

/* One row of the vertices a brush changes: the row, and its first and last vertex. */
typedef struct { int32_t y, x0, x1; } edBrushRow_t;

/* ed_terrain.c: the rows of vertices the chosen brush changes at a world point, south to north; a row off the map,
 * or outside a circle, is left out. The count. */
uint32_t Ed_BrushRows(float x, float y, edBrushRow_t rows[ED_MAX_BRUSH]);
/* The outline of those vertices' cells (half a tile around each) as a closed polygon in world x, y pairs, up the
 * west side and down the east. The number of corners, 0 when the brush is off the map. */
uint32_t Ed_BrushOutline(float x, float y, float pts[ED_OUTLINE_PTS * 2]);
/* ed_terrain.c: a stroke ended, having changed the map or not. One that changed nothing says why on the status bar,
 * in the editor's own words (UI\OpenWorkWorkEditStrings.txt); the next that changes something takes the line away. */
void Ed_StrokeEnded(edBrush_t tool, bool changed);

#endif
