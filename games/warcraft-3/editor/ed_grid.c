/*
 * ed_grid.c - what the viewport shows of the map's measures (docs/editor/grid.md). The View menu's Grid draws lines
 * on the ground every 512, 128 or 32 units: World Editor names the three "chunks", "cells" and "pathing" in its own
 * command list (WESTRING_WECOMMAND_TOGGLE_SHOWGRID_*), the terrain's tiles being 128 and a pathing cell 32. The tiles
 * outside the playable area (war3map.w3i's margins) are shaded in MapSizeDlg_BorderOverlay and outlined, the colour
 * the Map Size dialog gives them; the View menu's Camera Bounds outlines war3map.w3i's camera rectangle in
 * MapSizeDlg_CameraBounds. Everything is drawn on the ground in pieces a tile long, which are straight on it.
 * TODO: World Editor 1.29.2's grid colours are its preferences' (WESTRING_LARGEGRIDCOLOR and the two beside it),
 * whose defaults are not in its data, and its lines' reach is its code's: the colours here are the editor's own and
 * neither is compared. Its Grid is a submenu; Nuklear has none, so the choices are rows under the title.
 */
#include "ed_grid.h"
#include "ed_control.h"
#include "ed_props.h"
#include "games/warcraft-3/common/terrain.h"
#include <math.h>

#define ED_GRID_MIN_PX 24.0f   // pixels; lines nearer each other than this at the target: the next coarser grid drawn
#define ED_GRID_COARSER 4      // times; each grid's step over the next finer one's: 32, 128, 512, then 2048
#define ED_GRID_REACH 5000.0f  // world units; how far from the camera's target it draws at most: the pathing view's
#define ED_GRID_VIEW 3.0f      // camera distances; the reach when that is less: the window's top shows ground 2.7 away
#define ED_GRID_PIECE 4        // tiles; the side of the pieces the border's shade is cut into, so it follows the ground
#define ED_GRID_LINE 1.0f      // pixels; a grid line
#define ED_GRID_EDGE 2.0f      // pixels; the outlines of the playable area and the camera bounds

enum { T_GRID, T_NONE, T_LARGE, T_MEDIUM, T_SMALL, T_BOUNDS, T_COUNT };

static cstring_t const ed_grid_keys[T_COUNT] = {
    [T_GRID] = "WESTRING_MENU_GRID",
    [T_NONE] = "WESTRING_MENU_GRID_NONE",
    [T_LARGE] = "WESTRING_MENU_GRID_LARGE",
    [T_MEDIUM] = "WESTRING_MENU_GRID_MEDIUM",
    [T_SMALL] = "WESTRING_MENU_GRID_SMALL",
    [T_BOUNDS] = "WESTRING_MENU_CAMERABOUNDS",
};
/* world units; chunks of four tiles, the terrain's tiles, the pathing's cells */
static float const ed_grid_steps[GRID_COUNT] = { 0, 4 * TILE_SIZE, TILE_SIZE, TILE_SIZE / 4 };
/* the editor's own: white, fainter the finer the grid */
static struct nk_color const ed_grid_colors[GRID_COUNT] = {
    { 0 }, { 255, 255, 255, 120 }, { 255, 255, 255, 80 }, { 255, 255, 255, 50 },
};

/* One straight line on the ground: along x at y = c, or along y at x = c, from a to b, px thick. */
typedef struct {
    bool along_x;
    float c, a, b, px;
    struct nk_color color;
} edGridLine_t;

/* The feature's state: the texts, what the View menu chose, and for the frame being drawn its canvas, the part of
 * the map it draws on (left, bottom, right, top) and what it drew. */
static struct {
    char text[T_COUNT][ED_MAX_STRING];
    edGrid_t size;
    nk_bool bounds;
    struct nk_command_buffer *out;
    float box[4];
    edGridDrawn_t drawn;
} edg;

void Ed_LoadGrid(stbIniCache_t const *ini) {
    FOR_LOOP(i, T_COUNT) Ed_Resolve(ini, ed_grid_keys[i], edg.text[i]);
}

void Ed_SetGrid(edGrid_t size, bool bounds) { edg.size = size, edg.bounds = bounds; }
cstring_t Ed_GridName(edGrid_t size) { return edg.text[T_NONE + size]; }
void Ed_GridChoose(edGrid_t size) { edg.size = size; }
edGridDrawn_t const *Ed_GridDrawn(void) { return &edg.drawn; }

void Ed_GridMenu(void) {
    nk_layout_row_dynamic(ed.nk, nk_widget_height(ed.nk), 1);
    nk_label(ed.nk, edg.text[T_GRID], NK_TEXT_LEFT);
    FOR_LOOP(i, GRID_COUNT) if (nk_option_label(ed.nk, Ed_GridName(i), edg.size == (edGrid_t)i))
        Ed_GridChoose(i);
    nk_checkbox_label(ed.nk, edg.text[T_BOUNDS], &edg.bounds);
}

/* The next tile line after t along an axis whose tiles begin at origin, no farther than end. */
static float Ed_GridNext(float t, float origin, float end) {
    return MIN(origin + (floorf((t - origin) / TILE_SIZE + 0.001f) + 1) * TILE_SIZE, end);
}

/* A line cut to the frame's box and drawn tile by tile, each piece straight on the ground; a piece with an end behind
 * the camera or wholly off the window is left out. */
static void Ed_GridLine(edGridLine_t const *l) {
    int const u = l->along_x ? 0 : 1, v = 1 - u;
    float const origin = ed.doc.w3e->center[u], w = (float)ed.window.width, h = (float)ed.window.height;
    float const a = MAX(l->a, edg.box[u]), b = MIN(l->b, edg.box[u + 2]);
    struct nk_vec2 p = { 0 }, q;
    bool had = false;
    if (l->c < edg.box[v] || l->c > edg.box[v + 2] || a >= b) return;
    for (float t = a;; t = Ed_GridNext(t, origin, b)) {
        float const x = l->along_x ? t : l->c, y = l->along_x ? l->c : t;
        bool const ok = Ed_Project(x, y, ed.re->GetHeightAtPoint(x, y), &q);
        bool const off = MAX(p.x, q.x) < 0 || MAX(p.y, q.y) < 0 || MIN(p.x, q.x) > w || MIN(p.y, q.y) > h;
        if (had && ok && !off) nk_stroke_line(edg.out, p.x, p.y, q.x, q.y, l->px, l->color), edg.drawn.segs++;
        p = q, had = ok;
        if (t >= b) break;
    }
}

/* A rectangle's four sides (left, bottom, right, top) on the ground. */
static void Ed_GridRect(float const r[4], struct nk_color color) {
    FOR_LOOP(i, 2) Ed_GridLine(&(edGridLine_t){ true, r[1 + 2 * i], r[0], r[2], ED_GRID_EDGE, color });
    FOR_LOOP(i, 2) Ed_GridLine(&(edGridLine_t){ false, r[2 * i], r[1], r[3], ED_GRID_EDGE, color });
}

/* A rectangle of the border shaded, cut to the frame's box and into pieces ED_GRID_PIECE tiles a side. */
static void Ed_GridShade(float const r[4]) {
    float const *box = edg.box, side = ED_GRID_PIECE * (float)TILE_SIZE;
    float const x0 = MAX(r[0], box[0]), y0 = MAX(r[1], box[1]), x1 = MIN(r[2], box[2]), y1 = MIN(r[3], box[3]);
    for (float y = y0; y < y1; y += side) {
        for (float x = x0; x < x1; x += side) {
            float const piece[4] = { x, y, MIN(x + side, x1), MIN(y + side, y1) };
            if (Ed_GroundQuad(edg.out, piece, edp.border)) edg.drawn.shades++;
        }
    }
}

/* The grid step this frame draws: the chosen one, or the next coarser while its lines would be too near each other
 * at the camera's target. */
static float Ed_GridStep(void) {
    float const px = ed.window.height / (2 * ed.cam.dist * tanf(ed.cam.fov * (float)M_PI / 360.0f)); /* per unit */
    float step = ed_grid_steps[edg.size];
    while (step > 0 && step * px < ED_GRID_MIN_PX) step *= ED_GRID_COARSER;
    return step;
}

/* The tiles outside the playable area shaded, and the playable area outlined in the shade's colour. */
static void Ed_GridBorder(float const map[4]) {
    int32_t const *m = ed.doc.w3i->margins; /* left, right, bottom, top, in tiles */
    float const t = (float)TILE_SIZE;
    float const play[4] = { map[0] + m[0] * t, map[1] + m[2] * t, map[2] - m[1] * t, map[3] - m[3] * t };
    Ed_GridShade((float[4]){ map[0], map[1], play[0], map[3] });
    Ed_GridShade((float[4]){ play[2], map[1], map[2], map[3] });
    Ed_GridShade((float[4]){ play[0], map[1], play[2], play[1] });
    Ed_GridShade((float[4]){ play[0], play[3], play[2], map[3] });
    Ed_GridRect(play, nk_rgba(edp.border.r, edp.border.g, edp.border.b, 255));
}

void Ed_DrawGrid(struct nk_command_buffer *out) {
    float const reach = MIN(ED_GRID_REACH, ED_GRID_VIEW * ed.cam.dist), step = Ed_GridStep();
    float const *at = &ed.cam.pos.x;
    struct nk_color const color = ed_grid_colors[edg.size];
    float map[4];
    edg.drawn = (edGridDrawn_t){ step }, edg.out = out;
    if (!ed.doc.open) return;
    Ed_MapRect(map);
    FOR_LOOP(i, 2) edg.box[i] = MAX(map[i], at[i] - reach), edg.box[i + 2] = MIN(map[i + 2], at[i] + reach);
    if (ed.doc.w3i) Ed_GridBorder(map);
    FOR_LOOP(u, step > 0 ? 2 : 0) {
        float const first = map[u] + ceilf((edg.box[u] - map[u]) / step) * step;
        for (float c = first; c <= edg.box[u + 2]; c += step, edg.drawn.lines++)
            Ed_GridLine(&(edGridLine_t){ u == 1, c, map[1 - u], map[3 - u], ED_GRID_LINE, color });
    }
    if (ed.doc.w3i && edg.bounds) Ed_GridRect(ed.doc.w3i->camera, edp.camera);
}
