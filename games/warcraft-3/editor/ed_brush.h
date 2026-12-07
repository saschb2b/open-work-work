/*
 * ed_brush.h - the terrain palette's brushes by what a stroke of each does (ed_terrain.c's strokes, ed_ui.c's
 * palette, docs/editor/terrain.md). Part of ed_local.h, which includes it: it stands in a file of its own so that
 * header keeps under its size limit.
 */
#ifndef ed_brush_h
#define ed_brush_h

/* What a stroke does: World Editor's height brushes in [HeightBrushes]' row order, which World Editor's code gives
 * their actions; Apply Texture's ground tile and its [MiscBrushes] Blight, Nothing (Boundary) and Unnothing (Remove
 * Boundary); Apply Cliff's [CliffBrushes] in row order (their keys name them: WESTRING_DECTWO to WESTRING_INCTWO),
 * then [MiscBrushes] DeepWater, ShallowWater and Ramp. */
typedef enum {
    BRUSH_RAISE, BRUSH_LOWER, BRUSH_PLATEAU, BRUSH_NOISE, BRUSH_SMOOTH,
    BRUSH_TILE, BRUSH_BLIGHT, BRUSH_BOUNDARY, BRUSH_UNBOUNDARY,
    BRUSH_DEC_TWO, BRUSH_DEC_ONE, BRUSH_SAME_LEVEL, BRUSH_INC_ONE, BRUSH_INC_TWO,
    BRUSH_DEEP_WATER, BRUSH_SHALLOW_WATER, BRUSH_RAMP,
    BRUSH_COUNT
} edBrush_t;

#endif
