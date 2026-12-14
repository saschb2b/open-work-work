/*
 * ed_paint.c - the Doodad palette's Paint mode (docs/editor/doodad-paint.md). World Editor 1.29.2 places one doodad a
 * click, so a forest is hundreds of clicks; ed_scatter strews one for a script. Paint is that brush in the maker's
 * hand: with the switch on and a doodad chosen, a left press on the map strews Density doodads at random inside the
 * Brush Size circle around the pointer, and holding the button and moving strews again each time the pointer has
 * gone half the radius. Each doodad is placed as a click places it (Ed_PlaceAt: the palette's variation and scale
 * options, a creation number of its own), where ed_scatter's rules let it stand (ed_scatter.h: not on a cliff's edge
 * or the boundary, on dry ground or for a lily pad on water, ED_SCATTER_SPACING from every other doodad). The stroke
 * is one edit named World Editor's WESTRING_UNDO_ADD_DOODAD (ed_batch.c), which one Undo takes back whole.
 */
#include "ed_paint.h"
#include "ed_batch.h"
#include "ed_doodad.h"
#include "ed_ownstr.h"
#include "ed_scatter.h"
#include "editor/edp_theme.h"
#include <math.h>

#define ED_PAINT_TRIES 12      // points drawn per doodad a step asks for before a crowded circle gives up on it
#define ED_PAINT_STEP 0.5f     // of the brush's radius: how far the pointer goes before a held stroke strews again,
                               // so the circles of two steps overlap and a drag leaves no gaps
#define ED_PAINT_SEGS 32       // corners of the brush's circle as drawn
#define ED_PAINT_LINE 1.5f     // pixels; the circle's line, as thin as the terrain brush's outline

/* The texts beyond World Editor's (UI\OpenWorkWorkEditStrings.txt); Brush Size is its WESTRING_BRUSHSIZE. */
typedef enum { PT_PAINT, PT_DENSITY, PT_COUNT } edPaintString_t;

static cstring_t const ed_paint_keys[PT_COUNT] = {
    [PT_PAINT] = "OWWSTRING_DOODADPAINT",
    [PT_DENSITY] = "OWWSTRING_DOODADPAINT_DENSITY",
};

static char ed_paint_text[PT_COUNT][ED_MAX_STRING];
static bool ed_paint_read;

edPaint_t edpaint = { .size = 2, .density = 3 };

static void Ed_PaintRead(void) {
    if (!ed_paint_read) Ed_OwnStrings(ed_paint_keys, PT_COUNT, ed_paint_text), ed_paint_read = true;
}

/* Whether a press would paint: the switch on and an object of the Doodad palette chosen. */
static bool Ed_PaintArmed(void) { return edpaint.on && edd.object >= 0; }
static float Ed_PaintRadius(void) { return (float)edpaint.size * TILE_SIZE; }

float Ed_PaintHeight(void) { return ED_PAINT_ROWS * ((float)ed.button + ed.nk->style.window.spacing.y); }

void Ed_PaintRows(void) {
    struct nk_context *nk = ed.nk;
    Ed_PaintRead();
    nk_layout_row_dynamic(nk, (float)ed.button, 1);
    nk_checkbox_label(nk, ed_paint_text[PT_PAINT], &edpaint.on);
    nk_property_int(nk, Ed_Text(S_BRUSHSIZE), 1, &edpaint.size, ED_PAINT_MAX_SIZE, 1, 1);
    nk_property_int(nk, ed_paint_text[PT_DENSITY], 1, &edpaint.density, ED_PAINT_MAX_DENSITY, 1, 1);
}

/* One step of a stroke at x, y: Density doodads, each on the first of ED_PAINT_TRIES points of the circle (uniform
 * over its area, drawn from the palette's generator) the ground takes and no doodad crowds. Ed_Place ends a drag under
 * way (an edit made by other means mid-drag ends it); the stroke's own placements are its part, so its drag is set
 * aside while they are made and the batch stays open. */
static void Ed_PaintStep(float x, float y) {
    edObject_t const *o = &edd.objects[edd.object];
    bool const floats = o->table == W3_PLACE_DOODADS && o->row->floats;
    float const r = Ed_PaintRadius();
    ed.drag = DRAG_NONE;
    FOR_LOOP(k, (uint32_t)edpaint.density) FOR_LOOP(t, ED_PAINT_TRIES) {
        float const d = r * sqrtf(W3_Fraction(&edd.rng, false)), a = 2.0f * (float)M_PI * W3_Fraction(&edd.rng, false);
        float const pos[2] = { x + d * cosf(a), y + d * sinf(a) };
        if (Ed_ScatterGround(pos, floats) != SC_COUNT || Ed_ScatterCrowded(pos, ED_SCATTER_SPACING)) continue;
        Ed_PlaceAt(pos[0], pos[1]);
        break;
    }
    ed.drag = DRAG_PAINT, edpaint.at[0] = x, edpaint.at[1] = y;
}

bool Ed_PaintEvent(SDL_Event const *e) {
    vec3_t hit;
    if (e->type == SDL_MOUSEBUTTONDOWN) {
        if (e->button.button != SDL_BUTTON_LEFT || !Ed_PaintArmed() || !Ed_Trace(e->button.x, e->button.y, &hit)) return false;
        Ed_BatchBegin(), Ed_BatchName(S_UNDO_ADD_DOODAD);
        Ed_PaintStep(hit.x, hit.y);
        return true;
    }
    if (e->type != SDL_MOUSEMOTION || ed.drag != DRAG_PAINT) return false;
    if (Ed_Trace(e->motion.x, e->motion.y, &hit) && hypotf(hit.x - edpaint.at[0], hit.y - edpaint.at[1]) >= Ed_PaintRadius() * ED_PAINT_STEP)
        Ed_PaintStep(hit.x, hit.y);
    return true;
}

void Ed_PaintEnd(void) { Ed_BatchClose(); }

void Ed_DrawPaint(struct nk_command_buffer *out) {
    float pts[ED_PAINT_SEGS * 2];
    vec3_t hit;
    if (!Ed_PaintArmed() || (!ed.over_map && ed.drag != DRAG_PAINT) || !Ed_Trace(ed.pointer.x, ed.pointer.y, &hit)) return;
    FOR_LOOP(i, ED_PAINT_SEGS) {
        float const a = 2.0f * (float)M_PI * (float)i / ED_PAINT_SEGS, x = hit.x + Ed_PaintRadius() * cosf(a);
        float const y = hit.y + Ed_PaintRadius() * sinf(a);
        struct nk_vec2 p;
        if (!Ed_Project(x, y, ed.re->GetHeightAtPoint(x, y), &p)) return;
        pts[2 * i] = p.x, pts[2 * i + 1] = p.y;
    }
    nk_stroke_polygon(out, pts, ED_PAINT_SEGS, ED_PAINT_LINE, Edp_Theme()->accent);
}
