/*
 * ed_brushmark.c - a terrain brush in the viewport (docs/editor/terrain.md). Under the pointer the ground the brush
 * would change is outlined: the cells around its vertices as one closed line, light over dark so it shows on grass
 * and on snow; the marks before it were one small white dot a vertex, lost on light ground. A stroke that ends
 * without a change says so on the status bar: a ramp brush over ground without a cliff did nothing and said nothing.
 * TODO: World Editor 1.29.2 draws its terrain cursor itself (WESTRING_PREFS_TERRAINCURSOR); its shape and colour are
 * not compared, and it has no message for a stroke that does nothing: the words are the editor's own.
 */
#include "ed_brushmark.h"
#include "ed_unit.h"
#include "ed_view.h"
#include "games/warcraft-3/common/terrain.h"

#define ED_OUTLINE_LINE 2.0f // pixels; the outline's light line
#define ED_OUTLINE_HALO 4.0f // pixels; the dark line under it, a pixel showing on either side

enum { STROKE_NOTHING, STROKE_NORAMP, STROKE_TEXTS };

static struct nk_color const ed_outline = { 255, 255, 255, 255 }, ed_outline_halo = { 0, 0, 0, 170 };
static cstring_t const ed_stroke_keys[STROKE_TEXTS] = {
    [STROKE_NOTHING] = "OWWSTRING_STROKE_NOTHING",
    [STROKE_NORAMP] = "OWWSTRING_STROKE_NORAMP",
};
static char ed_stroke_text[STROKE_TEXTS][ED_MAX_STRING + MAX_PATHLEN]; /* as long as the status bar's line */
static bool ed_stroke_read;

uint32_t Ed_BrushOutline(float x, float y, float pts[ED_OUTLINE_PTS * 2]) {
    edBrushRow_t rows[ED_MAX_BRUSH];
    uint32_t const n = Ed_BrushRows(x, y, rows);
    float const *o = ed.doc.w3e->center, t = (float)TILE_SIZE;
    FOR_LOOP(j, n) {
        edBrushRow_t const *r = &rows[j];
        float const west = o[0] + (r->x0 - 0.5f) * t, east = o[0] + (r->x1 + 0.5f) * t;
        float const south = o[1] + (r->y - 0.5f) * t, north = o[1] + (r->y + 0.5f) * t;
        float *up = &pts[4 * j], *down = &pts[4 * (2 * n - 1 - j)]; /* the west side up, the east side down */
        up[0] = west, up[1] = south, up[2] = west, up[3] = north;
        down[0] = east, down[1] = north, down[2] = east, down[3] = south;
    }
    return 4 * n;
}

/* The outline of the ground the chosen brush would change where the pointer is, on the ground. */
void Ed_DrawBrush(struct nk_command_buffer *out) {
    float pts[ED_OUTLINE_PTS * 2];
    vec3_t hit;
    if (ed.brush.tool < 0 || (!ed.over_map && ed.drag != DRAG_BRUSH)) return;
    if (!ed.re->TraceLocation(&ed.view, ed.pointer.x, ed.pointer.y, &hit)) return;
    uint32_t const n = Ed_BrushOutline(hit.x, hit.y, pts);
    FOR_LOOP(i, n) {
        struct nk_vec2 p;
        if (!Ed_Project(pts[2 * i], pts[2 * i + 1], ed.re->GetHeightAtPoint(pts[2 * i], pts[2 * i + 1]), &p)) return;
        pts[2 * i] = p.x, pts[2 * i + 1] = p.y;
    }
    if (!n) return;
    nk_stroke_polygon(out, pts, (int)n, ED_OUTLINE_HALO, ed_outline_halo);
    nk_stroke_polygon(out, pts, (int)n, ED_OUTLINE_LINE, ed_outline);
}

/* The editor's own words for a stroke that did nothing, read when the first one ends; a key the file lacks is logged
 * and shown as the key. */
static void Ed_StrokeTexts(void) {
    char *own = Ed_ReadText("UI\\OpenWorkWorkEditStrings.txt");
    stbIniCache_t ini = { 0 };
    bool const ok = own && Stb_IniCacheLoadBuffer(&ini, own);
    FOR_LOOP(i, STROKE_TEXTS) {
        cstring_t const text = ok ? Stb_IniCacheFind(&ini, "OpenWorkWorkEditStrings", ed_stroke_keys[i]) : NULL;
        if (!text) fprintf(stderr, "editor: UI\\OpenWorkWorkEditStrings.txt has no %s\n", ed_stroke_keys[i]);
        snprintf(ed_stroke_text[i], sizeof(ed_stroke_text[i]), "%s", text ? text : ed_stroke_keys[i]);
    }
    Stb_IniCacheFree(&ini), free(own), ed_stroke_read = true;
}

void Ed_StrokeEnded(edBrush_t tool, bool changed) {
    if (!ed_stroke_read) Ed_StrokeTexts();
    cstring_t const why = ed_stroke_text[tool == BRUSH_RAMP ? STROKE_NORAMP : STROKE_NOTHING];
    if (!changed) snprintf(ed.status, sizeof(ed.status), "%s", why);
    else FOR_LOOP(i, STROKE_TEXTS) if (!strcmp(ed.status, ed_stroke_text[i])) ed.status[0] = '\0';
}
