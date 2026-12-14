/*
 * ed_clipterrain.c - terrain on the clipboard (docs/editor/clipboard.md). Under the Terrain palette a selection
 * rectangle also takes the vertices under it, outlined on the ground; Copy keeps them whole (height, tiles, cliff
 * level, water, flags), with the vertex nearest the selection's main object as the pivot the objects are measured
 * from. A paste puts the pivot on the vertex nearest the pointer and writes the vertices about it, mirrored or turned
 * as the clipboard has been, as one terrain edit (ed_terrain.c's, with its lifts and pathing) inside the paste's
 * batch, named World Editor's WESTRING_UNDO_PASTE_TERRAIN. A turn about a vertex keeps every vertex on the grid.
 *
 * TODO: World Editor 1.29.2's terrain copy (that its Terrain palette's selection takes the vertices, what it copies
 * of them, that it pastes the objects with them) is its code's and not measured; its data names "Paste Terrain".
 */
#include "ed_clipterrain.h"
#include "ed_doodad.h"
#include "ed_region.h"
#include "ed_select.h"
#include <math.h>
#include <stdlib.h>

static struct nk_color const ed_clipt_color = { 255, 255, 255, 255 }; /* the selection's white */

/* The selected vertices and the clipboard's. sel: first x, first y, last x, last y, while on. verts: w by h vertices
 * of the open map's file version, row by row; pivot: the vertex the paste turns and snaps about, from the first; m:
 * the mirrors and turns since the copy, (m0 x + m1 y, m2 x + m3 y). */
static struct {
    bool on;
    int32_t sel[4];
    uint8_t *verts;
    int32_t w, h, pivot[2];
    int8_t m[4];
} edct;

static float Ed_ClipTerrX(int32_t x) { return ed.doc.w3e->center[0] + (float)x * TILE_SIZE; }
static float Ed_ClipTerrY(int32_t y) { return ed.doc.w3e->center[1] + (float)y * TILE_SIZE; }
/* The map's vertex nearest a world point, on the map. */
static int32_t Ed_ClipTerrNear(float v, float lo, uint32_t n) { return MIN(MAX((int32_t)lroundf((v - lo) / TILE_SIZE), 0), (int32_t)n - 1); }

void Ed_ClipTerrNone(void) { edct.on = false; }
bool Ed_ClipTerrSelected(void) { return edct.on && ed.doc.open && ed.doc.w3e && edd.palette == PALETTE_TERRAIN; }
bool Ed_ClipTerrHas(void) { return edct.verts != NULL; }
void Ed_ClipTerrClear(void) { free(edct.verts), edct.verts = NULL; }

/* The vertices whose ground point the window rectangle holds, as the rectangle's objects are, make the selection:
 * the smallest block of vertices around them. None held, none is selected. */
void Ed_ClipTerrSweep(struct nk_rect r) {
    int32_t box[4] = { INT32_MAX, INT32_MAX, -1, -1 };
    edct.on = false;
    if (!ed.doc.open || !ed.doc.w3e || edd.palette != PALETTE_TERRAIN) return;
    FOR_LOOP(y, ed.doc.w3e->height) FOR_LOOP(x, ed.doc.w3e->width) {
        float const wx = Ed_ClipTerrX((int32_t)x), wy = Ed_ClipTerrY((int32_t)y);
        struct nk_vec2 p;
        if (!Ed_Project(wx, wy, ed.re->GetHeightAtPoint(wx, wy), &p) || p.x < r.x || p.y < r.y || p.x > r.x + r.w || p.y > r.y + r.h) continue;
        box[0] = MIN(box[0], (int32_t)x), box[1] = MIN(box[1], (int32_t)y), box[2] = MAX(box[2], (int32_t)x), box[3] = MAX(box[3], (int32_t)y);
    }
    if (box[2] < 0) return;
    memcpy(edct.sel, box, sizeof(box)), edct.on = true;
}

/* The pivot: the vertex nearest the main object, or with none the middle of the selected block. */
bool Ed_ClipTerrPivot(float main[2], bool centre) {
    if (!Ed_ClipTerrSelected()) return false;
    int32_t const x = centre ? (edct.sel[0] + edct.sel[2]) / 2 : Ed_ClipTerrNear(main[0], ed.doc.w3e->center[0], ed.doc.w3e->width);
    int32_t const y = centre ? (edct.sel[1] + edct.sel[3]) / 2 : Ed_ClipTerrNear(main[1], ed.doc.w3e->center[1], ed.doc.w3e->height);
    main[0] = Ed_ClipTerrX(x), main[1] = Ed_ClipTerrY(y);
    return true;
}

/* The selected block onto the clipboard, the selection clipped to the map (a map's size does not change under it
 * today, but a selection outlives edits). Without memory the clipboard holds no vertices. */
void Ed_ClipTerrCopy(float const pivot[2]) {
    int32_t const x0 = MIN(edct.sel[0], (int32_t)ed.doc.w3e->width - 1), y0 = MIN(edct.sel[1], (int32_t)ed.doc.w3e->height - 1);
    int32_t const w = MIN(edct.sel[2], (int32_t)ed.doc.w3e->width - 1) - x0 + 1, h = MIN(edct.sel[3], (int32_t)ed.doc.w3e->height - 1) - y0 + 1;
    size_t const row = (size_t)w * Ed_VertSize();
    Ed_ClipTerrClear();
    edct.verts = malloc(row * (size_t)h);
    if (!edct.verts) return (void)Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory to copy %d by %d vertices", w, h);
    FOR_LOOP(j, h) memcpy(edct.verts + (size_t)j * row, Ed_Vert(Ed_Verts(), (uint32_t)x0, (uint32_t)(y0 + j)), row);
    edct.w = w, edct.h = h;
    edct.pivot[0] = Ed_ClipTerrNear(pivot[0], ed.doc.w3e->center[0], ed.doc.w3e->width) - x0;
    edct.pivot[1] = Ed_ClipTerrNear(pivot[1], ed.doc.w3e->center[1], ed.doc.w3e->height) - y0;
    memcpy(edct.m, (int8_t[]){ 1, 0, 0, 1 }, sizeof(edct.m));
}

/* One more mirror or turn after those the clipboard had: t times m. */
void Ed_ClipTerrTurn(int8_t const t[4]) {
    int8_t const *m = edct.m;
    int8_t const r[4] = { t[0] * m[0] + t[1] * m[2], t[0] * m[1] + t[1] * m[3], t[2] * m[0] + t[3] * m[2], t[2] * m[1] + t[3] * m[3] };
    memcpy(edct.m, r, sizeof(r));
}

void Ed_ClipTerrSnap(float *x, float *y) {
    *x = Ed_ClipTerrX(Ed_ClipTerrNear(*x, ed.doc.w3e->center[0], ed.doc.w3e->width));
    *y = Ed_ClipTerrY(Ed_ClipTerrNear(*y, ed.doc.w3e->center[1], ed.doc.w3e->height));
}

/* Where clipboard vertex i, j lands with the pivot on map vertex px, py. */
static void Ed_ClipTerrTo(int32_t i, int32_t j, int32_t px, int32_t py, int32_t to[2]) {
    int32_t const dx = i - edct.pivot[0], dy = j - edct.pivot[1];
    to[0] = px + edct.m[0] * dx + edct.m[1] * dy, to[1] = py + edct.m[2] * dx + edct.m[3] * dy;
}

/* The clipboard's vertices about the map vertex at x, y (a snapped point), as one terrain edit; those that land off
 * the map are left out. */
void Ed_ClipTerrPaste(float x, float y) {
    int32_t const px = Ed_ClipTerrNear(x, ed.doc.w3e->center[0], ed.doc.w3e->width), py = Ed_ClipTerrNear(y, ed.doc.w3e->center[1], ed.doc.w3e->height);
    uint32_t const sz = Ed_VertSize();
    uint8_t *before = malloc(Ed_VertBytes());
    if (!before) return (void)Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for the pasted terrain's undo");
    memcpy(before, Ed_Verts(), Ed_VertBytes());
    FOR_LOOP(j, edct.h) FOR_LOOP(i, edct.w) {
        int32_t to[2];
        Ed_ClipTerrTo((int32_t)i, (int32_t)j, px, py, to);
        if (to[0] < 0 || to[1] < 0 || to[0] >= (int32_t)ed.doc.w3e->width || to[1] >= (int32_t)ed.doc.w3e->height) continue;
        memcpy(Ed_Vert(Ed_Verts(), (uint32_t)to[0], (uint32_t)to[1]), edct.verts + ((size_t)j * edct.w + i) * sz, sz);
    }
    Ed_TerrainPush(&(edCmd_t){ .kind = CMD_TERRAIN }, before);
    Ed_Redraw();
}

/* A block of map vertices, first to last, outlined on the ground. */
static void Ed_ClipTerrOutline(struct nk_command_buffer *out, int32_t const a[2], int32_t const b[2]) {
    float const rect[4] = { Ed_ClipTerrX(MIN(a[0], b[0])), Ed_ClipTerrY(MIN(a[1], b[1])), Ed_ClipTerrX(MAX(a[0], b[0])), Ed_ClipTerrY(MAX(a[1], b[1])) };
    float pts[8];
    if (Ed_GroundRect(rect, pts)) nk_stroke_polygon(out, pts, 4, ED_SEL_LINE, ed_clipt_color);
}

void Ed_DrawTerrSelection(struct nk_command_buffer *out) {
    if (Ed_ClipTerrSelected()) Ed_ClipTerrOutline(out, edct.sel, edct.sel + 2);
}

/* Where a paste with the pointer's snapped point at x, y would write the vertices. */
void Ed_DrawTerrPasting(struct nk_command_buffer *out, float x, float y) {
    int32_t const px = Ed_ClipTerrNear(x, ed.doc.w3e->center[0], ed.doc.w3e->width), py = Ed_ClipTerrNear(y, ed.doc.w3e->center[1], ed.doc.w3e->height);
    int32_t a[2], b[2];
    if (!Ed_ClipTerrHas()) return;
    Ed_ClipTerrTo(0, 0, px, py, a), Ed_ClipTerrTo(edct.w - 1, edct.h - 1, px, py, b);
    Ed_ClipTerrOutline(out, a, b);
}
