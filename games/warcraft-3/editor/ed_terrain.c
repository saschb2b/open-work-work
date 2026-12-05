/*
 * ed_terrain.c - World Editor's height brushes on war3map.w3e (docs/editor.md): Raise, Lower, Plateau, Noise and Smooth
 * in [HeightBrushes]' row order, as a circle or a square of the size the terrain palette chose. A press starts a stroke
 * that applies the brush again every tick while the button is down; let go, the vertices it changed become one edit in
 * the history, which also carries the doodads and units standing on them up or down with the ground and rebuilds the
 * pathing around them (ed_path.c). The renderer redraws the terrain from the encoded file (re->UpdateMapFile), changed
 * segments only.
 */
#include "ed_local.h"
#include <math.h>
#include "games/warcraft-3/common/terrain.h"

#define ED_BRUSH_DOT 3.0f // pixels; half the side of the mark on each vertex under the brush

_Static_assert(offsetof(w3eVertex_t, height) == 0 && offsetof(w3eVertex12_t, height) == 0,
               "the brushes read a vertex's height as its first two bytes in both versions");

static struct nk_color const ed_brush_dot = { 255, 255, 255, 220 };

/* The vertices one application covers: n by n from x0, y0; the centre the fall-off counts from. */
typedef struct {
    int32_t x0, y0, n;
    float cx, cy;
    bool square;
} edFoot_t;

uint32_t Ed_VertSize(void) { return ed.doc.w3e->version >= 12 ? sizeof(w3eVertex12_t) : sizeof(w3eVertex_t); }
uint8_t *Ed_Verts(void) {
    return ed.doc.w3e->version >= 12 ? (uint8_t *)ed.doc.w3e->verts12 : (uint8_t *)ed.doc.w3e->verts;
}
static size_t Ed_VertBytes(void) { return (size_t)ed.doc.w3e->width * ed.doc.w3e->height * Ed_VertSize(); }
static uint8_t *Ed_Vert(uint8_t *verts, uint32_t x, uint32_t y) {
    return verts + ((size_t)y * ed.doc.w3e->width + x) * Ed_VertSize();
}
uint16_t Ed_Height(uint32_t x, uint32_t y) {
    uint8_t const *v = Ed_Vert(Ed_Verts(), x, y);
    return (uint16_t)(v[0] | v[1] << 8);
}
static void Ed_SetHeight(uint32_t x, uint32_t y, uint16_t h) {
    uint8_t *v = Ed_Vert(Ed_Verts(), x, y);
    v[0] = (uint8_t)h, v[1] = (uint8_t)(h >> 8);
}

/* A vertex's ground in world units, as the game and renderer decode it (common/terrain.h): height, cliff layer. */
static float Ed_VertZ(uint8_t *verts, uint32_t x, uint32_t y) {
    uint8_t const *v = Ed_Vert(verts, x, y);
    size_t const cliff = ed.doc.w3e->version >= 12 ? offsetof(w3eVertex12_t, cliff) : offsetof(w3eVertex_t, cliff);
    return (float)(DECODE_HEIGHT((int32_t)(v[0] | v[1] << 8)) + (v[cliff] & 0x0F) * TILE_SIZE - HEIGHT_COR);
}

/* The ground at a world point, between its cell's four vertices; at the map's edge, the edge's. */
static float Ed_GroundZ(uint8_t *verts, float x, float y) {
    w3eFile_t const *w3e = ed.doc.w3e;
    float const gx = MAX(0, MIN((x - w3e->center[0]) / TILE_SIZE, w3e->width - 1.0f));
    float const gy = MAX(0, MIN((y - w3e->center[1]) / TILE_SIZE, w3e->height - 1.0f));
    uint32_t const ix = MIN((uint32_t)gx, w3e->width - 2), iy = MIN((uint32_t)gy, w3e->height - 2);
    float const fx = gx - ix, fy = gy - iy;
    float const s = Ed_VertZ(verts, ix, iy) * (1 - fx) + Ed_VertZ(verts, ix + 1, iy) * fx;
    float const n = Ed_VertZ(verts, ix, iy + 1) * (1 - fx) + Ed_VertZ(verts, ix + 1, iy + 1) * fx;
    return s * (1 - fy) + n * fy;
}

/* The brush at a world point: an odd size centres on the nearest vertex, an even one on the nearest cell's middle.
 * [BrushShapes] row 0 is the circle with [BrushSizes00], row 1 the square with [BrushSizes01]. */
static edFoot_t Ed_Footprint(float x, float y) {
    w3eFile_t const *w3e = ed.doc.w3e;
    edPalette_t const *sizes = &ed.pal[PAL_SIZE_CIRCLE + ed.brush.shape];
    int32_t const n = ed.brush.size < sizes->count ? MAX(1, (int32_t)sizes->rows[ed.brush.size].value) : 1;
    float const gx = (x - w3e->center[0]) / TILE_SIZE, gy = (y - w3e->center[1]) / TILE_SIZE;
    int32_t const x0 = (int32_t)lroundf(gx - (n - 1) * 0.5f), y0 = (int32_t)lroundf(gy - (n - 1) * 0.5f);
    return (edFoot_t){ x0, y0, n, x0 + (n - 1) * 0.5f, y0 + (n - 1) * 0.5f, ed.brush.shape == 1 };
}

/* How much of one application vertex (x, y) takes: 1 at the centre, falling off towards the edge; 0 outside a circle
 * as wide as the size, or off the map. */
static float Ed_Weight(edFoot_t const *f, int32_t x, int32_t y) {
    float const dx = fabsf(x - f->cx), dy = fabsf(y - f->cy), r = f->n * 0.5f;
    float const d = f->square ? MAX(dx, dy) : sqrtf(dx * dx + dy * dy), t = d / (r + 0.5f);
    if (x < 0 || y < 0 || x >= (int32_t)ed.doc.w3e->width || y >= (int32_t)ed.doc.w3e->height) return 0;
    return !f->square && d > r ? 0 : 1 - t * t;
}

/* Noise's numbers: a linear congruential generator, -1 to 1. */
static float Ed_Random(void) {
    ed.brush.rng = ed.brush.rng * 1664525u + 1013904223u;
    return (float)(ed.brush.rng >> 8) / (float)(1u << 23) - 1.0f;
}

/* The height of the vertex nearest a world point. */
static uint16_t Ed_NearestHeight(float x, float y) {
    w3eFile_t const *w3e = ed.doc.w3e;
    int32_t const gx = (int32_t)lroundf((x - w3e->center[0]) / TILE_SIZE);
    int32_t const gy = (int32_t)lroundf((y - w3e->center[1]) / TILE_SIZE);
    int32_t const vx = MAX(0, MIN(gx, (int32_t)w3e->width - 1)), vy = MAX(0, MIN(gy, (int32_t)w3e->height - 1));
    return Ed_Height((uint32_t)vx, (uint32_t)vy);
}

/* One application of a brush at a world point on the document's vertices; true when a height changed. Smooth averages
 * the heights as they were before this application, so the order the vertices are visited in does not count. */
bool Ed_BrushTick(edBrush_t tool, float x, float y) {
    edFoot_t const f = Ed_Footprint(x, y);
    int32_t const w = (int32_t)ed.doc.w3e->width, h = (int32_t)ed.doc.w3e->height;
    uint16_t was[ED_MAX_BRUSH + 2][ED_MAX_BRUSH + 2]; /* the footprint and a ring around it, edges repeated */
    bool changed = false;
    FOR_LOOP(j, f.n + 2) FOR_LOOP(i, f.n + 2) {
        int32_t const vx = MAX(0, MIN(f.x0 + (int32_t)i - 1, w - 1)), vy = MAX(0, MIN(f.y0 + (int32_t)j - 1, h - 1));
        was[j][i] = Ed_Height((uint32_t)vx, (uint32_t)vy);
    }
    FOR_LOOP(j, f.n) FOR_LOOP(i, f.n) {
        int32_t const vx = f.x0 + (int32_t)i, vy = f.y0 + (int32_t)j;
        float const wt = Ed_Weight(&f, vx, vy), old = was[j + 1][i + 1];
        float avg = 0, to = old;
        if (wt <= 0) continue;
        FOR_LOOP(k, 9) avg += was[j + k / 3][i + k % 3] / 9.0f;
        switch (tool) {
        case BRUSH_RAISE: to = old + ED_RAISE_STEP * wt; break;
        case BRUSH_LOWER: to = old - ED_RAISE_STEP * wt; break;
        case BRUSH_PLATEAU: to = ed.brush.level; break;
        case BRUSH_NOISE: to = old + Ed_Random() * ED_NOISE_STEP * wt; break;
        case BRUSH_SMOOTH: to = old + (avg - old) * wt; break;
        default: break;
        }
        uint16_t const nh = (uint16_t)MAX(ED_HEIGHT_MIN, MIN(lroundf(to), ED_HEIGHT_MAX));
        if (nh != was[j + 1][i + 1]) Ed_SetHeight((uint32_t)vx, (uint32_t)vy, nh), changed = true;
    }
    return changed;
}

/* The renderer redraws the terrain from the file as the document has it now. */
static void Ed_Redraw(void) {
    uint8_t *out;
    uint32_t size;
    char err[160] = "";
    if (!W3_EncodeFile(W3F_W3E, ed.doc.w3e, &out, &size, err, sizeof(err))) {
        Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "war3map.w3e does not encode: %s", err);
        return;
    }
    if (!ed.re->UpdateMapFile("war3map.w3e", out, size))
        Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "the renderer kept the terrain it had; its message says why");
    free(out);
}

/* A press with a height brush: the vertices as they are, then the first application. Plateau keeps the height of the
 * vertex nearest the press for the whole stroke. */
bool Ed_BrushBegin(float x, float y) {
    size_t const bytes = Ed_VertBytes();
    free(ed.brush.before);
    if (!(ed.brush.before = malloc(bytes)))
        return Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for a terrain stroke"), false;
    memcpy(ed.brush.before, Ed_Verts(), bytes);
    ed.brush.level = Ed_NearestHeight(x, y), ed.brush.rng = (ed.time * 2654435761u) | 1;
    ed.brush.at[0] = x, ed.brush.at[1] = y, ed.brush.next = ed.time + ED_BRUSH_TICK;
    if (Ed_BrushTick((edBrush_t)ed.brush.tool, x, y)) Ed_Redraw();
    return true;
}

void Ed_BrushMove(float x, float y) { ed.brush.at[0] = x, ed.brush.at[1] = y; }

/* While the button is down the brush applies once a tick where the pointer is. */
void Ed_BrushFrame(void) {
    if (ed.drag != DRAG_BRUSH || !ed.brush.before || ed.time < ed.brush.next) return;
    ed.brush.next = ed.time + ED_BRUSH_TICK;
    if (Ed_BrushTick((edBrush_t)ed.brush.tool, ed.brush.at[0], ed.brush.at[1])) Ed_Redraw();
}

/* Each doodad and unit whose ground moved, its z before and after; counted into lifts when it is NULL. */
static uint32_t Ed_Lifts(uint8_t *before, edLift_t *lifts) {
    uint32_t count = 0;
    for (edLayer_t layer = LAYER_DOODADS; layer <= LAYER_UNITS; layer++) {
        edList_t const *list = Ed_List(layer);
        FOR_LOOP(i, list ? ARRAY_COUNT(list->recs) : 0) {
            float const *pos = Ed_Pos(layer, i);
            float const dz = Ed_GroundZ(Ed_Verts(), pos[0], pos[1]) - Ed_GroundZ(before, pos[0], pos[1]);
            if (dz == 0) continue;
            if (lifts) lifts[count] = (edLift_t){ layer, i, pos[2], pos[2] + dz };
            count++;
        }
    }
    return count;
}

/* The stroke ends: the rectangle of vertices it changed, before and after, and what stood on them become one edit. Out
 * of memory, the stroke is taken back rather than kept without its undo. */
void Ed_BrushEnd(void) {
    uint8_t *before = ed.brush.before, *verts = Ed_Verts();
    uint32_t const w = ed.doc.w3e->width, h = ed.doc.w3e->height, sz = Ed_VertSize();
    uint32_t x0 = w, y0 = h, x1 = 0, y1 = 0;
    ed.brush.before = NULL;
    if (!before) return;
    FOR_LOOP(y, h) FOR_LOOP(x, w) if (memcmp(Ed_Vert(before, x, y), Ed_Vert(verts, x, y), sz))
        x0 = MIN(x0, x), y0 = MIN(y0, y), x1 = MAX(x1, x), y1 = MAX(y1, y);
    if (x0 > x1) {
        free(before);
        return;
    }
    edCmd_t cmd = { .kind = CMD_TERRAIN, .rec.terrain = { .x = x0, .y = y0, .w = x1 - x0 + 1, .h = y1 - y0 + 1 } };
    edTerrainCmd_t *t = &cmd.rec.terrain;
    size_t const row = (size_t)t->w * sz, half = row * t->h;
    uint32_t const lifts = Ed_Lifts(before, NULL);
    t->verts = malloc(2 * half), t->lifts = lifts ? malloc(lifts * sizeof(*t->lifts)) : NULL;
    if (!t->verts || (lifts && !t->lifts)) {
        memcpy(verts, before, Ed_VertBytes());
        Ed_TerrainFree(&cmd), free(before), Ed_Redraw();
        Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for the terrain stroke's undo; the stroke is taken back");
        return;
    }
    FOR_LOOP(j, t->h) memcpy(t->verts + j * row, Ed_Vert(before, x0, y0 + j), row),
                      memcpy(t->verts + half + j * row, Ed_Vert(verts, x0, y0 + j), row);
    ARRAY_COUNT(t->lifts) = Ed_Lifts(before, t->lifts);
    FOR_EACH_ARRAY(edLift_t, l, t->lifts) Ed_Pos(l->layer, l->index)[2] = l->to;
    free(before);
    /* The pathing was left alone during the stroke: the cells around the changed vertices are rebuilt once. */
    cmd.path = (edPathCmd_t){ .at = { W3_VertexCells(x0, y0, t->w, t->h) }, .count = 1 };
    Ed_PathBegin(&cmd), Ed_PathEnd(&cmd);
    Ed_Push(&cmd);
}

/* Undo puts the rectangle and the lifted z back as they were, redo as the stroke left them. */
void Ed_TerrainApply(edCmd_t const *cmd, bool forward) {
    edTerrainCmd_t const *t = &cmd->rec.terrain;
    size_t const row = (size_t)t->w * Ed_VertSize();
    FOR_LOOP(j, t->h) memcpy(Ed_Vert(Ed_Verts(), t->x, t->y + j), t->verts + (forward ? row * t->h : 0) + j * row, row);
    FOR_EACH_ARRAY(edLift_t, l, t->lifts) Ed_Pos(l->layer, l->index)[2] = forward ? l->to : l->from;
    Ed_Redraw();
}

void Ed_TerrainFree(edCmd_t *cmd) {
    free(cmd->rec.terrain.verts), free(cmd->rec.terrain.lifts);
    cmd->rec.terrain.verts = NULL, cmd->rec.terrain.lifts = NULL;
}

/* The vertices a height brush would change where the pointer is, a mark on each. */
void Ed_DrawBrush(struct nk_command_buffer *out) {
    vec3_t hit;
    if (ed.brush.tool < 0 || (!ed.over_map && ed.drag != DRAG_BRUSH)) return;
    if (!ed.re->TraceLocation(&ed.view, ed.pointer.x, ed.pointer.y, &hit)) return;
    edFoot_t const f = Ed_Footprint(hit.x, hit.y);
    FOR_LOOP(j, f.n) FOR_LOOP(i, f.n) {
        int32_t const vx = f.x0 + (int32_t)i, vy = f.y0 + (int32_t)j;
        struct nk_vec2 p;
        if (Ed_Weight(&f, vx, vy) <= 0) continue;
        float const wx = ed.doc.w3e->center[0] + vx * (float)TILE_SIZE;
        float const wy = ed.doc.w3e->center[1] + vy * (float)TILE_SIZE;
        float const d = ED_BRUSH_DOT;
        if (!Ed_Project(wx, wy, Ed_VertZ(Ed_Verts(), (uint32_t)vx, (uint32_t)vy), &p)) continue;
        nk_fill_circle(out, nk_rect(p.x - d, p.y - d, 2 * d, 2 * d), ed_brush_dot);
    }
}
