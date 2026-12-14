/*
 * ed_font.h - the editor's font baked at the screen's device pixels (ed_font.c, docs/editor/ui-scale.md). ed_main.c
 * calls Ed_FontInit at Init and Ed_FontFrame before each frame's UI; ed_gl.c snaps each frame's textured corners
 * with Ed_SnapVerts.
 */
#ifndef ed_font_h
#define ed_font_h

#include "ed_local.h"

/* Device pixels per editor pixel: the UI scale times the drawable's pixels per window pixel (EdGL_Density). */
float Ed_DevicePixels(void);
/* The first bake, at Init: the atlas of an editor that ran before in this process is gone. */
void Ed_FontInit(void);
/* Bakes the font, the first time and whenever Ed_DevicePixels changed since; laid out at ED_FONT_SIZE all along. */
void Ed_FontFrame(void);
/* The size the font is baked at, in device pixels; 0 before the first bake. */
float Ed_FontPixels(void);
/* Moves every textured corner to the nearest whole device pixel at ratio device pixels per editor pixel: count
 * vertices of stride bytes, each starting with its place and texture place as floats (x, y, u, v). A corner with the
 * null texture's place (null_uv) is a shape's and keeps its place, which anti-aliasing chose. */
void Ed_SnapVerts(void *verts, size_t count, size_t stride, struct nk_vec2 null_uv, float ratio);

#endif
