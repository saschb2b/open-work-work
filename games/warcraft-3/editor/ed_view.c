/*
 * ed_view.c - the viewport: the map through the game's renderer with tools/maptool.c's camera, the overlays the View
 * menu toggles (pathing, regions, cameras, and the markers of placements without a model) drawn over it, the
 * placements as their models (ed_models.c), and picking and dragging them; the Region and Camera palettes take the
 * mouse while they are shown (ed_region.c). The overlays are Nuklear shapes on a background canvas drawn after the map.
 */
#include "ed_objprops.h"
#include "ed_paint.h"
#include "ed_unit.h"
#include "ed_models.h"
#include "ed_control.h"
#include "ed_grid.h"
#include "ed_region.h"
#include "ed_ghost.h"
#include "ed_select.h"
#include "ed_clip.h"
#include "ed_sym.h"
#include "ed_eyedrop.h"
#include "ed_pan.h"
#include "ed_camps.h"
#include <math.h>
#include "games/warcraft-3/common/terrain.h"

#define ED_CAM_DIST 1650.0f   // world units; the camera's distance from its target when a map opens, maptool's
#define ED_CAM_MIN 400.0f     // world units; the closest zoom, maptool's
#define ED_CAM_MAX 4000.0f    // world units; the farthest zoom, maptool's, inside the far plane
#define ED_CAM_ZOOM 0.85f     // distance factor per mouse wheel step, maptool's
#define ED_CAM_FOV 50.0f      // degrees; vertical field of view, maptool's
#define ED_CAM_PITCH 326.0f   // degrees; the view angle about x, maptool's: 270 - AoA 304, 34 degrees off the vertical
                              // (56 down from the horizon); the identity view looks straight down
#define ED_CAM_NEAR 100.0f    // world units; near plane, maptool's
#define ED_CAM_FAR 5000.0f    // world units; a camera's far clipping (bj_CAMERA_DEFAULT_FARZ), the pathing view's reach
#define ED_FAR_PAD 2048.0f    // world units; added to the view's far plane: the 16 cliff levels of 128 a map may rise
#define ED_TARGET_DROP 128.0f // world units; the camera target sits this far below the ground, maptool's
#define ED_SHADOW_SCALE 0.65f // of the map's longer side; half the sun's shadow square, maptool's
#define ED_SHADOW_PAD 600.0f  // world units; added to that half side, maptool's
#define ED_PICK_RADIUS 10.0f  // pixels; how near a click must be to a marker to pick it
#define ED_MARKER 4.0f        // pixels; half the side of a doodad or unit marker
#define ED_PATH_MIN_PX 12.0f  // pixels; the smallest pathing run the overlay draws: zoomed out, runs step over cells
#define ED_REGION_LINE 2.0f   // pixels; region outline thickness

static vec3_t const ed_sun = { -40, 0, 60 }; /* maptool's sun angles, degrees */

/* Pathing tints over war3map.wpm cells, first match wins; the bits are the game's (common/terrain.h). */
static struct {
    uint8_t mask;
    struct nk_color color;
} const ed_path_tints[] = {
    { WC3_PATH_UNWALKABLE, { 230, 40, 40, 110 } },
    { WC3_PATH_UNBUILDABLE, { 40, 90, 230, 90 } },
    { WC3_PATH_BLIGHTED, { 160, 60, 200, 90 } },
};

/* Marker colours of the placement layers and the cameras' targets. */
static struct nk_color const ed_marker_colors[LAYER_COUNT] = {
    [LAYER_DOODADS] = { 90, 220, 90, 230 },
    [LAYER_UNITS] = { 255, 170, 40, 240 },
    [LAYER_CAMERAS] = { 80, 200, 255, 240 },
};
static struct nk_color const ed_selected = { 255, 255, 255, 255 };

/* The map's south-west corner and its size in world units, from war3map.w3e. */
static vec2_t Ed_MapOrigin(void) { return (vec2_t){ ed.doc.w3e->center[0], ed.doc.w3e->center[1] }; }
static vec2_t Ed_MapSize(void) {
    return (vec2_t){ (ed.doc.w3e->width - 1) * (float)TILE_SIZE, (ed.doc.w3e->height - 1) * (float)TILE_SIZE };
}

void Ed_MapRect(float out[4]) {
    vec2_t const origin = Ed_MapOrigin(), size = Ed_MapSize();
    out[0] = origin.x, out[1] = origin.y, out[2] = origin.x + size.x, out[3] = origin.y + size.y;
}

/* ed_camera (ed_control.c): the target on a world point, its distance within the wheel's zoom; false (logged), the
 * camera as it was, for a distance outside it. */
bool Ed_SetCamera(float x, float y, float dist) {
    if (dist >= ED_CAM_MIN && dist <= ED_CAM_MAX) return ed.cam.pos = (vec2_t){ x, y }, ed.cam.dist = dist, true;
    fprintf(stderr, "editor: error: ed_camera: the distance is %g to %g, not %g\n", ED_CAM_MIN, ED_CAM_MAX, dist);
    return false;
}

/* A camera distance within the wheel's zoom. */
float Ed_ClampZoom(float dist) { return MAX(ED_CAM_MIN, MIN(ED_CAM_MAX, dist)); }

void Ed_ResetCamera(void) {
    vec2_t const origin = Ed_MapOrigin(), size = Ed_MapSize();
    ed.cam.pos = (vec2_t){ origin.x + size.x * 0.5f, origin.y + size.y * 0.5f };
    ed.cam.angles = (vec3_t){ ED_CAM_PITCH, 0, 0 };
    ed.cam.dist = ED_CAM_DIST, ed.cam.fov = ED_CAM_FOV;
}

/* The view's far plane, behind the map's farthest corner: the eye is the camera's distance from its target, and no
 * point of the map is farther from the target than that corner (ED_FAR_PAD for its height), so the plane never cuts
 * the map, however far the wheel or a camera takes the view and however level it looks. It was ED_CAM_FAR, which left
 * a black band across the top of the view at the farthest zoom and nothing at all for a camera 5000 away. */
static float Ed_FarPlane(void) {
    vec2_t const origin = Ed_MapOrigin(), size = Ed_MapSize(), at = ed.cam.pos;
    float const dx = MAX(at.x - origin.x, origin.x + size.x - at.x), dy = MAX(at.y - origin.y, origin.y + size.y - at.y);
    return ed.cam.dist + sqrtf(dx * dx + dy * dy) + ED_FAR_PAD;
}

/* maptool's BuildMapCamera on the editor's camera. */
static void Ed_BuildView(uint32_t msec) {
    vec2_t const size = Ed_MapSize();
    float const aspect = ed.window.height ? (float)ed.window.width / ed.window.height : 1.0f;
    vec2_t const at = ed.cam.pos;
    vec3_t const target = { at.x, at.y, ed.re->GetHeightAtPoint(at.x, at.y) - ED_TARGET_DROP };
    quaternion_t const quat = Quaternion_fromEuler(&ed.cam.angles, ROTATE_ZYX);
    mat4_t proj, look;
    /* RDF_NOFOG: the editor shows the whole map, as the World Editor does. Without it the renderer reads its own fog
     * of war, which no server ever filled, and the map draws black. waterBaseColor: the neutral tint the client gives
     * a game that publishes none; the terrain shader multiplies water by it, and the zero this view used to carry
     * drew every water tile with alpha 0, so the editor showed the sea floor where the minimap showed water. */
    ed.view = (viewDef_t){ .target = target, .viewport = { 0, 0, 1, 1 }, .scissor = { 0, 0, 1, 1 }, .time = ed.time,
                           .deltaTime = msec, .rdflags = RDF_NOFOG, .terrain_mask = ed.doc.blight,
                           .waterBaseColor = { 1.0f, 1.0f, 1.0f, 1.0f } };
    Matrix4_perspective(&proj, ed.cam.fov, aspect, ED_CAM_NEAR, Ed_FarPlane());
    Matrix4_fromViewQuat(&target, &quat, ed.cam.dist, &look);
    Matrix4_multiply(&proj, &look, &ed.view.viewProjectionMatrix);
    Matrix4_sunLight(&ed_sun, &target, MAX(size.x, size.y) * ED_SHADOW_SCALE + ED_SHADOW_PAD, &ed.view.lightMatrix);
    Matrix4_identity(&ed.view.textureMatrix);
}

/* A world point in window pixels; false when it is behind the camera. */
bool Ed_Trace(float x, float y, vec3_t *hit) { return ed.re->TraceLocation(&ed.view, x * ed.scale, y * ed.scale, hit); }

bool Ed_Project(float x, float y, float z, struct nk_vec2 *out) {
    mat4_t const *m = &ed.view.viewProjectionMatrix;
    if (m->v[3] * x + m->v[7] * y + m->v[11] * z + m->v[15] <= 0) return false;
    vec3_t const ndc = Matrix4_multiply_vector3(m, &(vec3_t){ x, y, z });
    *out = nk_vec2((ndc.x + 1) * 0.5f * ed.window.width, (1 - ndc.y) * 0.5f * ed.window.height);
    return true;
}

/* A point on the ground, in window pixels: false behind the camera or off the window. */
static bool Ed_Ground(float x, float y, struct nk_vec2 *out) {
    return Ed_Project(x, y, ed.re->GetHeightAtPoint(x, y), out) && out->x >= 0 && out->y >= 0 &&
           out->x <= ed.window.width && out->y <= ed.window.height;
}

static void Ed_DrawMarkers(struct nk_command_buffer *out, edLayer_t layer, uint32_t *budget) {
    edList_t const *list = Ed_List(layer);
    if (!list || !ed.layers[layer]) return;
    FOR_LOOP(i, ARRAY_COUNT(list->recs)) {
        float const *pos = Ed_Pos(layer, i);
        bool const sel = Ed_Selected(layer, i);
        float const half = sel ? ED_MARKER * 1.5f : ED_MARKER;
        edModel_t const *m = Ed_RecordModel(layer, i);
        struct nk_vec2 p;
        if ((m && m->model) || !Ed_Ground(pos[0], pos[1], &p)) continue;
        if (!*budget) {
            ed.crowded = true;
            return;
        }
        (*budget)--;
        nk_fill_rect(out, nk_rect(p.x - half, p.y - half, half * 2, half * 2), 0, sel ? ed_selected : ed_marker_colors[layer]);
    }
}

/* A rectangle on the ground (left, bottom, right, top, as w3r stores regions) in window pixels, corner by corner
 * counter-clockwise from the south-west; false when a corner is behind the camera. */
bool Ed_GroundRect(float const rect[4], float pts[8]) {
    static int const corner[4][2] = { { 0, 1 }, { 2, 1 }, { 2, 3 }, { 0, 3 } };
    FOR_LOOP(i, 4) {
        float const x = rect[corner[i][0]], y = rect[corner[i][1]];
        struct nk_vec2 p;
        if (!Ed_Project(x, y, ed.re->GetHeightAtPoint(x, y), &p)) return false;
        pts[i * 2] = p.x, pts[i * 2 + 1] = p.y;
    }
    return true;
}

/* A tinted rectangle on the ground; false when it is behind the camera or off the window. */
bool Ed_GroundQuad(struct nk_command_buffer *out, float const rect[4], struct nk_color color) {
    float pts[8], lo[2] = { 1e9f, 1e9f }, hi[2] = { -1e9f, -1e9f };
    if (!Ed_GroundRect(rect, pts)) return false;
    FOR_LOOP(i, 4) lo[0] = MIN(lo[0], pts[i * 2]), lo[1] = MIN(lo[1], pts[i * 2 + 1]),
                   hi[0] = MAX(hi[0], pts[i * 2]), hi[1] = MAX(hi[1], pts[i * 2 + 1]);
    if (hi[0] < 0 || hi[1] < 0 || lo[0] > ed.window.width || lo[1] > ed.window.height) return false;
    nk_fill_polygon(out, pts, 4, color);
    return true;
}

static int Ed_PathTint(uint8_t cell) {
    FOR_LOOP(i, sizeof(ed_path_tints) / sizeof(*ed_path_tints)) if (cell & ed_path_tints[i].mask) return (int)i;
    return -1;
}

/* war3map.wpm as tinted runs on the ground: cell (x, y) is row y from the map's south edge. Cells within ED_CAM_FAR
 * of the camera's target are visited; zoomed out, a run steps over several cells (the step keeps a cell at least
 * ED_PATH_MIN_PX wide at the target) and takes the tint of the first cell of each step. */
static void Ed_DrawPathing(struct nk_command_buffer *out) {
    wpmFile_t const *wpm = ed.doc.wpm;
    if (!wpm || !ed.layers[LAYER_PATHING] || !wpm->width || !wpm->height) return;
    vec2_t const origin = Ed_MapOrigin(), size = Ed_MapSize();
    float const cw = size.x / wpm->width, ch = size.y / wpm->height;
    float const px = ed.window.height / (2 * ed.cam.dist * tanf(ed.cam.fov * (float)M_PI / 360.0f)); /* per unit */
    int32_t step = 1, budget = ED_MAX_PATH_RUNS;
    while (cw * step * px < ED_PATH_MIN_PX) step *= 2;
    int32_t const reach = (int32_t)(ED_CAM_FAR / cw) / step * step;
    int32_t const cx = (int32_t)((ed.cam.pos.x - origin.x) / cw) / step * step;
    int32_t const cy = (int32_t)((ed.cam.pos.y - origin.y) / ch) / step * step;
    int32_t const x0 = MAX(0, cx - reach), x1 = MIN((int32_t)wpm->width, cx + reach);
    int32_t const y0 = MAX(0, cy - reach), y1 = MIN((int32_t)wpm->height, cy + reach);
    for (int32_t y = y0; y < y1; y += step) {
        float const wy0 = origin.y + y * ch, wy1 = origin.y + MIN(y + step, y1) * ch;
        int run = -1, start = x0;
        for (int32_t x = x0; x <= x1; x += step) {
            int const tint = x < x1 ? Ed_PathTint(wpm->cells[(size_t)y * wpm->width + x]) : -1;
            if (tint == run) continue;
            if (run >= 0 && !budget) {
                ed.crowded = true;
                return;
            }
            struct nk_color const color = run >= 0 ? ed_path_tints[run].color : nk_rgba(0, 0, 0, 0);
            float const rect[4] = { origin.x + start * cw, wy0, origin.x + MIN(x, x1) * cw, wy1 };
            if (run >= 0 && Ed_GroundQuad(out, rect, color)) budget--;
            run = tint, start = x;
        }
    }
}

/* The regions in their colours, each with its name; the selected one's outline white and twice as thick. */
static void Ed_DrawRegions(struct nk_command_buffer *out) {
    w3rFile_t const *w3r = ed.doc.place[LAYER_REGIONS];
    if (!w3r || !ed.layers[LAYER_REGIONS]) return;
    FOR_EACH_ARRAY(w3rRegion_t, r, w3r->regions) {
        struct nk_color const color = nk_rgba(r->color[2], r->color[1], r->color[0], 255);
        bool const sel = ed.sel.layer == LAYER_REGIONS && ed.sel.index == (int32_t)(r - w3r->regions);
        float pts[8];
        if (!Ed_GroundRect(r->rect, pts)) continue;
        nk_fill_polygon(out, pts, 4, nk_rgba(color.r, color.g, color.b, 40));
        nk_stroke_polygon(out, pts, 4, sel ? 2 * ED_REGION_LINE : ED_REGION_LINE, sel ? ed_selected : color);
        if (r->name) {
            struct nk_user_font const *font = ed.nk->style.font;
            int const len = (int)strlen(r->name);
            float const w = font->width(font->userdata, font->height, r->name, len);
            nk_draw_text(out, nk_rect(pts[6] + 4, pts[7] + 2, w + 2, font->height + 2), r->name, len, font, nk_rgba(0, 0, 0, 0), color);
        }
    }
}

/* The overlays: one background window as large as the window, drawn behind the menus and dialogs. */
static void Ed_DrawOverlays(void) {
    struct nk_context *nk = ed.nk;
    uint32_t budget = ED_MAX_MARKERS;
    bool const was = ed.crowded;
    ed.crowded = false;
    nk_style_push_style_item(nk, &nk->style.window.fixed_background, nk_style_item_hide());
    nk_style_push_vec2(nk, &nk->style.window.padding, nk_vec2(0, 0));
    if (nk_begin(nk, "overlay", nk_rect(0, 0, (float)ed.window.width, (float)ed.window.height),
                 NK_WINDOW_BACKGROUND | NK_WINDOW_NO_INPUT | NK_WINDOW_NO_SCROLLBAR)) {
        struct nk_command_buffer *out = nk_window_get_canvas(nk);
        Ed_DrawGrid(out);
        Ed_DrawPathing(out);
        Ed_DrawRegions(out);
        Ed_DrawMarkers(out, LAYER_DOODADS, &budget);
        Ed_DrawMarkers(out, LAYER_UNITS, &budget);
        Ed_DrawMarkers(out, LAYER_CAMERAS, &budget);
        Ed_DrawCamps(out);
        Ed_DrawObjects(out);
        Ed_DrawSelection(out);
        Ed_DrawPasting(out), Ed_DrawSymmetry(out);
        Ed_DrawBrush(out), Ed_DrawPaint(out);
        Ed_DrawGhost(out);
        Ed_DrawPlacing(out), Ed_DrawUnitPlacing(out);
    }
    nk_end(nk);
    nk_style_pop_vec2(nk);
    nk_style_pop_style_item(nk);
    if (ed.crowded && !was) fprintf(stderr, "editor: more markers or pathing runs than one frame draws; zoom in\n");
}

void Ed_ViewFrame(uint32_t msec) {
    if (!ed.doc.open) return;
    Ed_BrushFrame();
    Ed_BuildView(msec);
    Ed_DrawModels();
    ed.re->RenderFrame(&ed.view);
    Ed_DrawOverlays();
}

/* The marker of the layers first to last whose position is nearest the pointer within ED_PICK_RADIUS; a later layer
 * wins a tie. -1: none. */
edPick_t Ed_PickMarker(float x, float y, edLayer_t first, edLayer_t last) {
    edPick_t best = { first, -1 };
    float near = ED_PICK_RADIUS * ED_PICK_RADIUS;
    for (edLayer_t layer = first; layer <= last; layer++) {
        edList_t const *list = Ed_List(layer);
        if (!list || !ed.layers[layer]) continue;
        FOR_LOOP(i, ARRAY_COUNT(list->recs)) {
            float const *pos = Ed_Pos(layer, i);
            struct nk_vec2 p;
            if (!Ed_Ground(pos[0], pos[1], &p)) continue;
            float const d = (p.x - x) * (p.x - x) + (p.y - y) * (p.y - y);
            if (d <= near) near = d, best = (edPick_t){ layer, (int32_t)i };
        }
    }
    return best;
}

/* The placement whose model is under the pointer, else the doodad or unit marker nearest it; units win a tie. */
edPick_t Ed_Pick(float x, float y) {
    edPick_t best;
    return Ed_PickModel(x, y, &best) ? best : Ed_PickMarker(x, y, LAYER_DOODADS, LAYER_UNITS);
}

/* An angle in degrees as 0 to 360. */
static float Ed_Degrees(float a) { return a - 360.0f * floorf(a / 360.0f); }

/* The view as a camera (the Camera palette's Create Camera and Set to Current View) and a camera as the view (View
 * Camera): rotation 90 - yaw and angle of attack 270 - pitch, as the game turns war3map.w3c's angles into a view's
 * (api_camera.h), its field of view in authored degrees (W3_CameraAuthoredFov), roll the view's. TODO: the target sits
 * ED_TARGET_DROP below the ground and its far plane is Ed_FarPlane's whatever the camera's: a camera from the view has z
 * offset 0 and far clipping ED_CAM_FAR, and World Editor 1.29.2's own view is not compared. */
void Ed_ViewCamera(w3cCamera_t *out) {
    *out = (w3cCamera_t){ .target = { ed.cam.pos.x, ed.cam.pos.y }, .rotation = Ed_Degrees(90 - ed.cam.angles.z),
                          .aoa = Ed_Degrees(270 - ed.cam.angles.x), .distance = ed.cam.dist, .roll = ed.cam.angles.y,
                          .fov = W3_CameraAuthoredFov(ed.cam.fov), .farz = ED_CAM_FAR, .nearz = ED_CAM_NEAR };
}

void Ed_SetView(w3cCamera_t const *c) {
    ed.cam.pos = (vec2_t){ c->target[0], c->target[1] };
    ed.cam.angles = (vec3_t){ Ed_Degrees(270 - c->aoa), c->roll, Ed_Degrees(90 - c->rotation) };
    ed.cam.dist = c->distance, ed.cam.fov = W3_CameraVerticalFov(c->fov);
}

/* A drag ends: a brush stroke becomes one terrain edit, what a drag moved one edit, a rectangle the selection. */
void Ed_EndDrag(void) {
    edDrag_t const drag = ed.drag;
    ed.drag = DRAG_NONE;
    if (drag == DRAG_BRUSH) Ed_BrushEnd();
    if (drag == DRAG_PAINT) Ed_PaintEnd();
    if (drag == DRAG_OBJECT) Ed_ObjectEnd();
    Ed_SelRelease(drag);
}

/* The mouse on the map: the Region and Camera palettes take it first while shown (Ed_ObjectEvent). With a height brush
 * chosen a left press starts a stroke (one terrain edit when it is let go); with an object of the Doodad or Unit
 * palette chosen it places one (one edit); without either the left button selects, draws the selection rectangle and
 * drags what is selected (ed_select.c), a double-click opens a marker's properties dialog (ed_objprops.c); any other
 * press pans (ed_pan.c), the wheel zooms. The Doodad palette's Paint mode takes a left press and the moves after it
 * (ed_paint.c).
 * TODO: World Editor 1.29.2 may place again while a held button moves on; not compared, a click places one. */
void Ed_ViewEvent(SDL_Event const *e) {
    vec3_t hit;
    if (!ed.doc.open) return;
    if (e->type == SDL_MOUSEBUTTONDOWN) Ed_PanPress(e->button.x, e->button.y);
    if (Ed_ObjectEvent(e)) return;
    switch (e->type) {
    case SDL_MOUSEBUTTONDOWN:
        if (Ed_ClipPress(e)) break; /* the pointer carries the clipboard: the click puts it down */
        if (Ed_SymPress(e)) break;  /* the Symmetry tool is armed: the click picks the part it copies */
        if (e->button.button == SDL_BUTTON_LEFT && (SDL_GetModState() & KMOD_ALT) &&
            Ed_EyedropClick((float)e->button.x, (float)e->button.y, (uint16_t)SDL_GetModState()))
            break;
        if (Ed_PaintEvent(e)) break; /* the Doodad palette's Paint mode: the press starts a stroke */
        if (e->button.button == SDL_BUTTON_LEFT && ed.brush.tool >= 0) {
            bool const on = Ed_Trace(e->button.x, e->button.y, &hit);
            ed.drag = on && Ed_BrushBegin(hit.x, hit.y) ? DRAG_BRUSH : DRAG_NONE;
            break;
        }
        if (e->button.button == SDL_BUTTON_LEFT && (edd.object >= 0 || edu.object >= 0)) {
            if (!Ed_Trace(e->button.x, e->button.y, &hit)) break;
            /* The ghost's check, at the press: a placement the pathing refuses is not made unless Shift is held. */
            ed.pointer = nk_vec2((float)e->button.x, (float)e->button.y), ed.over_map = true;
            if (Ed_PlacingBlocked() && !(SDL_GetModState() & KMOD_SHIFT)) break;
            if (edd.object >= 0) Ed_PlaceAt(hit.x, hit.y);
            else Ed_UnitPlaceAt(hit.x, hit.y);
            break;
        }
        if (e->button.button == SDL_BUTTON_LEFT) Ed_SelPress(e);
        else ed.drag = DRAG_PAN;
        break;
    case SDL_MOUSEMOTION:
        ed.pointer = nk_vec2((float)e->motion.x, (float)e->motion.y), ed.over_map = true;
        if (Ed_PaintEvent(e)) break;
        if (ed.drag == DRAG_BRUSH && Ed_Trace(e->motion.x, e->motion.y, &hit))
            Ed_BrushMove(hit.x, hit.y);
        else if (ed.drag == DRAG_PAN) Ed_PanTo(e->motion.x, e->motion.y);
        else if (ed.drag == DRAG_MOVE && Ed_Trace(e->motion.x, e->motion.y, &hit))
            Ed_SelDragTo(hit.x, hit.y);
        break;
    case SDL_MOUSEBUTTONUP:
        Ed_EndDrag();
        break;
    case SDL_MOUSEWHEEL:
        ed.cam.dist = Ed_ClampZoom(ed.cam.dist * powf(ED_CAM_ZOOM, (float)e->wheel.y));
        break;
    }
}
