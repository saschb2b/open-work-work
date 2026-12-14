/*
 * ed_pathview.c - the View menu's Pathing (docs/editor/pathing-view.md): war3map.wpm as tinted runs on the ground over
 * the whole map, and a legend chip in the viewport's top-left corner that names each tint with World Editor's own
 * strings (WESTRING_IMPASSABLE, WESTRING_UNBUILDABLE, WESTRING_BLIGHT) under the view's menu name. It used to draw only
 * the cells within 5000 units of the camera's target, so a melee map's far bases showed no pathing at all.
 * TODO: World Editor 1.29.2 tints its pathing view in colours of its own code, not of its data; the tints here are
 * the editor's own and not compared.
 */
#include "ed_pathview.h"
#include "ed_control.h"
#include "ed_region.h"
#include "ed_view.h"
#include "ed_workspace.h"
#include "games/warcraft-3/common/terrain.h"
#include <math.h>

#define ED_PATH_MIN_PX 12.0f   // pixels; the narrowest cell a band draws: a band nearer than that steps over cells
#define ED_PATH_MAX_STEP 64    // cells; the coarsest band, 2048 units: from the farthest zoom a cell is still 1 pixel
#define ED_PATH_PAD 8.0f       // pixels; the legend chip's inset from the viewport and its own padding
#define ED_PATH_GAP 4.0f       // pixels; between a swatch and its text, and between the chip's lines
#define ED_PATH_SWATCH 10.0f   // pixels; a tint's swatch in the legend
#define ED_PATH_CHIP_ALPHA 220 // of 255; the chip's background, the theme's panel colour over the map

enum { T_IMPASSABLE, T_UNBUILDABLE, T_BLIGHT, T_COUNT };

/* Pathing tints over war3map.wpm cells, first match wins; the bits are the game's (common/terrain.h). */
static struct {
    uint8_t mask;
    cstring_t key;
    struct nk_color color;
} const ed_path_tints[T_COUNT] = {
    [T_IMPASSABLE] = { WC3_PATH_UNWALKABLE, "WESTRING_IMPASSABLE", { 230, 40, 40, 110 } },
    [T_UNBUILDABLE] = { WC3_PATH_UNBUILDABLE, "WESTRING_UNBUILDABLE", { 40, 90, 230, 90 } },
    [T_BLIGHT] = { WC3_PATH_BLIGHTED, "WESTRING_BLIGHT", { 160, 60, 200, 90 } },
};

/* The feature's state: the legend's texts, and for the frame being drawn its canvas, the eye, the pixels a world
 * unit spans one unit away from it, and the runs it may still draw. */
static struct {
    char text[T_COUNT][ED_MAX_STRING];
    struct nk_command_buffer *out;
    vec3_t eye;
    float px;
    int32_t budget;
} edv;

void Ed_LoadPathView(stbIniCache_t const *ini) {
    FOR_LOOP(i, T_COUNT) Ed_Resolve(ini, ed_path_tints[i].key, edv.text[i]);
}

static int Ed_PathTint(uint8_t cell) {
    FOR_LOOP(i, T_COUNT) if (cell & ed_path_tints[i].mask) return (int)i;
    return -1;
}

/* The eye of the last frame's view: the point the view-projection sends to w = 0 with x = y = 0, its inverse's third
 * column. The camera can be any map camera, turned and tilted, so it is read off the view, not off the angles. */
static vec3_t Ed_PathEye(void) {
    mat4_t inv;
    Matrix4_inverse(&ed.view.viewProjectionMatrix, &inv);
    float const w = fabsf(inv.v[11]) > 1e-6f ? inv.v[11] : 1e-6f;
    return (vec3_t){ inv.v[8] / w, inv.v[9] / w, inv.v[10] / w };
}

/* Pixels a world unit spans at the point of a rectangle (left, bottom, right, top) on the ground nearest the eye. */
static float Ed_PathPx(float const r[4]) {
    float const x = MAX(r[0], MIN(r[2], edv.eye.x)), y = MAX(r[1], MIN(r[3], edv.eye.y));
    vec3_t const d = { x - edv.eye.x, y - edv.eye.y, ed.re->GetHeightAtPoint(x, y) - edv.eye.z };
    return edv.px / MAX(1.0f, sqrtf(d.x * d.x + d.y * d.y + d.z * d.z));
}

/* The corners of a rectangle on the ground that lie behind the camera, 0 to 4. */
static int Ed_PathBehind(float const r[4]) {
    static int const corner[4][2] = { { 0, 1 }, { 2, 1 }, { 2, 3 }, { 0, 3 } };
    struct nk_vec2 p;
    int n = 0;
    FOR_LOOP(i, 4) {
        float const x = r[corner[i][0]], y = r[corner[i][1]];
        n += !Ed_Project(x, y, ed.re->GetHeightAtPoint(x, y), &p);
    }
    return n;
}

/* One run: drawn whole when it lies in front of the camera, halved along its longer side while it straddles the
 * camera (a turned camera can stand over a long run), and not at all behind it; false once the budget is spent. */
static bool Ed_PathRun(float const r[4], float cell, struct nk_color color) {
    int const behind = Ed_PathBehind(r);
    float const w = r[2] - r[0], h = r[3] - r[1];
    if (behind == 4 || (behind && w <= cell && h <= cell)) return true;
    if (behind) {
        float const a[4] = { r[0], r[1], w >= h ? r[0] + w / 2 : r[2], w >= h ? r[3] : r[1] + h / 2 };
        float const b[4] = { w >= h ? a[2] : r[0], w >= h ? r[1] : a[3], r[2], r[3] };
        return Ed_PathRun(a, cell, color) && Ed_PathRun(b, cell, color);
    }
    if (!edv.budget) return ed.crowded = true, false;
    if (Ed_GroundQuad(edv.out, r, color)) edv.budget--;
    return true;
}

/* The band of rows from y: its step, the coarsest power of two that y is a multiple of, whose cells stay at least
 * ED_PATH_MIN_PX wide where the band is nearest the eye; a band farther away steps over more cells. */
static int32_t Ed_PathStep(float const map[4], float cw, float ch, int32_t y, int32_t rows) {
    int32_t step = 1;
    while (step < ED_PATH_MAX_STEP && !(y % (2 * step))) {
        float const band[4] = { map[0], map[1] + y * ch, map[2], map[1] + MIN(y + step, rows) * ch };
        if (cw * step * Ed_PathPx(band) >= ED_PATH_MIN_PX) break;
        step *= 2;
    }
    return step;
}

/* The runs of one band: each step's first cell gives its tint, and neighbouring steps of one tint make one run. */
static bool Ed_PathBand(wpmFile_t const *wpm, float const band[4], float cw, int32_t y, int32_t step) {
    int run = -1, start = 0, cols = (int32_t)wpm->width;
    for (int32_t x = 0; x <= cols; x += step) {
        int const tint = x < cols ? Ed_PathTint(wpm->cells[(size_t)y * wpm->width + x]) : -1;
        if (tint == run) continue;
        float const rect[4] = { band[0] + start * cw, band[1], band[0] + MIN(x, cols) * cw, band[3] };
        if (run >= 0 && !Ed_PathRun(rect, cw * step, ed_path_tints[run].color)) return false;
        run = tint, start = x;
    }
    return true;
}

static void Ed_PathText(float x, float y, cstring_t text, struct nk_color color) {
    struct nk_user_font const *font = ed.nk->style.font;
    int const len = (int)strlen(text);
    float const w = font->width(font->userdata, font->height, text, len);
    nk_draw_text(edv.out, nk_rect(x, y, w + 2, font->height + 2), text, len, font, nk_rgba(0, 0, 0, 0), color);
}

/* The legend chip: the view's name, then a swatch and World Editor's name for each tint. */
static void Ed_PathLegend(void) {
    struct nk_user_font const *font = ed.nk->style.font;
    edpTheme_t const *th = Edp_Theme();
    /* the dock's viewport, between the docked panels; Ed_WorkspaceCenterRect spans the window's width, under them */
    struct nk_rect const dock = Ed_WorkspaceDock()->rects.center;
    struct nk_rect const c = dock.w > 0 && dock.h > 0 ? dock : Ed_WorkspaceCenterRect(); /* before the first layout */
    cstring_t const title = ed.text[S_MENU_PATHING];
    float const line = font->height + ED_PATH_GAP;
    float w = font->width(font->userdata, font->height, title, (int)strlen(title));
    FOR_LOOP(i, T_COUNT) w = MAX(w, ED_PATH_SWATCH + ED_PATH_GAP +
                                        font->width(font->userdata, font->height, edv.text[i], (int)strlen(edv.text[i])));
    struct nk_rect const r = nk_rect(c.x + ED_PATH_PAD, c.y + ED_PATH_PAD, w + 2 * ED_PATH_PAD,
                                     line * (T_COUNT + 1) - ED_PATH_GAP + 2 * ED_PATH_PAD);
    nk_fill_rect(edv.out, r, EDP_RADIUS_SM, Edp_ColorAlpha(th->surface, ED_PATH_CHIP_ALPHA));
    Ed_PathText(r.x + ED_PATH_PAD, r.y + ED_PATH_PAD, title, th->text);
    FOR_LOOP(i, T_COUNT) {
        float const y = r.y + ED_PATH_PAD + line * (i + 1);
        struct nk_rect const sw = nk_rect(r.x + ED_PATH_PAD, y + (font->height - ED_PATH_SWATCH) / 2, ED_PATH_SWATCH, ED_PATH_SWATCH);
        nk_fill_rect(edv.out, sw, 0, Edp_ColorAlpha(ed_path_tints[i].color, 255));
        Ed_PathText(sw.x + ED_PATH_SWATCH + ED_PATH_GAP, y, edv.text[i], th->text_muted);
    }
}

/* war3map.wpm as tinted runs on the ground, cell (x, y) row y from the map's south edge, over the whole map: band by
 * band from the south, each band's step from its distance to the eye (Ed_PathStep), bands wholly behind the camera
 * skipped. The runs drawn stop at ED_MAX_PATH_RUNS, which marks the frame crowded. */
void Ed_DrawPathing(struct nk_command_buffer *out) {
    wpmFile_t const *wpm = ed.doc.wpm;
    if (!wpm || !ed.layers[LAYER_PATHING] || !wpm->width || !wpm->height) return;
    float map[4];
    Ed_MapRect(map);
    float const cw = (map[2] - map[0]) / wpm->width, ch = (map[3] - map[1]) / wpm->height;
    int32_t const rows = (int32_t)wpm->height;
    edv.out = out, edv.eye = Ed_PathEye(), edv.budget = ED_MAX_PATH_RUNS;
    edv.px = ed.window.height / (2 * tanf(ed.cam.fov * (float)M_PI / 360.0f));
    for (int32_t y = 0, step; y < rows; y += step) {
        step = Ed_PathStep(map, cw, ch, y, rows);
        float const band[4] = { map[0], map[1] + y * ch, map[2], map[1] + MIN(y + step, rows) * ch };
        if (Ed_PathBehind(band) < 4 && !Ed_PathBand(wpm, band, cw, y, step)) break;
    }
    Ed_PathLegend();
}
