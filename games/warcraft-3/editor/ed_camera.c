/*
 * ed_camera.c - World Editor's Camera palette (docs/editor/regions-and-cameras.md): Create Camera makes one of the
 * view (W3_NewCamera: near clipping 100, no roll, "Camera NNN"), View Selected Camera turns the view to it, Set Camera
 * to Current View gives it the view; with the palette shown a press on a camera's target selects it and drags it.
 * CameraPropsDialog edits its name and the nine values in war3map.w3c's order. Each change is one edit (ed_doc.c). The
 * game's script names its cameras gg_cam_* after them when the map is saved in World Editor: a rename here does not
 * change war3map.j.
 */
#include "ed_region.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

/* CameraPropsDialog's rows: a value of war3map.w3c's record each, in the file's order, and its label. */
static struct {
    size_t at;
    edRegionString_t text;
} const ed_camera_values[ED_CAMERA_VALUES] = {
    { offsetof(w3cCamera_t, target[0]), R_TARGX },
    { offsetof(w3cCamera_t, target[1]), R_TARGY },
    { offsetof(w3cCamera_t, zoffset), R_ZOFF },
    { offsetof(w3cCamera_t, rotation), R_DIR },
    { offsetof(w3cCamera_t, aoa), R_AOA },
    { offsetof(w3cCamera_t, distance), R_DIST },
    { offsetof(w3cCamera_t, roll), R_ROLL },
    { offsetof(w3cCamera_t, fov), R_FOV },
    { offsetof(w3cCamera_t, farz), R_FARZ },
};

static w3cFile_t *Ed_Cameras(void) { return ed.doc.place[LAYER_CAMERAS]; }
static w3cCamera_t *Ed_Camera(int32_t i) { return &Ed_Cameras()->cameras[i]; }
static float *Ed_Value(w3cCamera_t *c, uint32_t k) { return (float *)((uint8_t *)c + ed_camera_values[k].at); }
static bool Ed_HasCamera(void) { return ed.sel.layer == LAYER_CAMERAS && ed.sel.index >= 0; }

/* The two cameras hold the same values and name. */
static bool Ed_SameCamera(w3cCamera_t *a, w3cCamera_t *b) {
    FOR_LOOP(k, ED_CAMERA_VALUES) if (*Ed_Value(a, k) != *Ed_Value(b, k)) return false;
    return !strcmp(a->name ? a->name : "", b->name ? b->name : "");
}

/* Create Camera: a new camera of the view, one edit; out of memory is reported and nothing placed. */
static void Ed_CreateCamera(void) {
    w3cCamera_t view, c;
    Ed_ViewCamera(&view);
    bool const made = W3_NewCamera(Ed_Cameras(), edr.text[R_CAMERA], &view, &c);
    if (!made) Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory");
    else if (!Ed_Place(LAYER_CAMERAS, &c)) W3_ReleaseRecord(W3F_W3C, &c);
}

void Ed_ViewCameraAt(uint32_t index) { Ed_SetView(Ed_Camera((int32_t)index)); }

/* Set Camera to Current View: the selected camera takes the view's values, its name and near clipping kept; one edit,
 * none when they are the same. */
static void Ed_CopyView(uint32_t i) {
    w3cCamera_t view, n;
    Ed_ViewCamera(&view);
    if (!W3_CopyCamera(Ed_Camera((int32_t)i), &n)) return Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory");
    FOR_LOOP(k, ED_CAMERA_VALUES) *Ed_Value(&n, k) = *Ed_Value(&view, k);
    if (Ed_SameCamera(&n, Ed_Camera((int32_t)i))) return W3_ReleaseRecord(W3F_W3C, &n);
    Ed_Modify(LAYER_CAMERAS, i, &n);
}

/* The Camera palette in the palette window's place, min_w wide or as wide as its longest button's text: Create
 * Camera, View Selected Camera and Set Camera to Current View (the last two greyed without a selected camera), under
 * them the map's cameras by name. TODO: World Editor 1.29.2's palette is a dialog resource of its own, not in its
 * data; this arrangement is not compared. */
void Ed_CameraPalette(float min_w) {
    static edRegionString_t const buttons[3] = { R_CAMERA_CREATE, R_CAMERA_MOVETO, R_CAMERA_COPY };
    struct nk_context *nk = ed.nk;
    struct nk_style_window const *s = &nk->style.window;
    struct nk_style_button const *bs = &nk->style.button;
    float const b = (float)ed.lay[LAY_BUTTONS].okc[1];
    float const pad = 2 * (s->padding.x + s->border + bs->padding.x + bs->border);
    float const h = Ed_TitleH() + 2 * s->padding.y + 2 * s->border + 3 * b + Ed_ObjectListH() + 5 * s->spacing.y;
    float w = min_w;
    FOR_LOOP(i, 3) w = MAX(w, Ed_TextWidth(edr.text[buttons[i]]) + pad + 2 * bs->rounding);
    struct nk_rect const r = nk_rect((float)ed.window.width - w, ED_MENU_H + ED_TOOLBAR_H, w, h);
    nk_flags const flags = NK_WINDOW_BORDER | NK_WINDOW_TITLE | Ed_BarFlags();
    if (nk_begin_titled(nk, "cameras", Ed_Text(S_PALETTE_CAMERAS), r, flags)) {
        nk_layout_row_dynamic(nk, b, 1);
        FOR_LOOP(i, 3) {
            bool const can = !i || Ed_HasCamera();
            if (!can) Ed_Grey(true);
            bool const hit = nk_button_label(nk, edr.text[buttons[i]]);
            if (!can) Ed_Grey(false);
            if (hit && i == 0) Ed_CreateCamera();
            else if (hit && i == 1) Ed_ViewCameraAt((uint32_t)ed.sel.index);
            else if (hit) Ed_CopyView((uint32_t)ed.sel.index);
        }
        Ed_ObjectList(LAYER_CAMERAS);
    }
    nk_end(nk);
}

/* The mouse on the map with the Camera palette shown: a left press on a camera's target selects it and drags it,
 * elsewhere it pans; the drag ends in Ed_CameraEnd. */
bool Ed_CameraEvent(SDL_Event const *e) {
    vec3_t hit;
    bool const drag = e->type == SDL_MOUSEMOTION && ed.drag == DRAG_OBJECT && edr.grab == GRAB_CAMERA;
    if (drag && ed.re->TraceLocation(&ed.view, e->motion.x, e->motion.y, &hit))
        Ed_Camera(ed.sel.index)->target[0] = hit.x, Ed_Camera(ed.sel.index)->target[1] = hit.y;
    if (e->type != SDL_MOUSEBUTTONDOWN || e->button.button != SDL_BUTTON_LEFT) return false;
    ed.sel = Ed_PickMarker((float)e->button.x, (float)e->button.y, LAYER_CAMERAS, LAYER_CAMERAS);
    /* A double click on a camera opens its properties and starts no drag, as on a region (ed_region.c). */
    if (ed.sel.index >= 0 && e->button.clicks >= 2) return Ed_OpenObject(LAYER_CAMERAS, (uint32_t)ed.sel.index), true;
    ed.drag = ed.sel.index >= 0 ? DRAG_OBJECT : DRAG_PAN, edr.grab = ed.sel.index >= 0 ? GRAB_CAMERA : GRAB_NONE;
    if (ed.sel.index >= 0) memcpy(edr.from, Ed_Camera(ed.sel.index)->target, 2 * sizeof(float));
    return true;
}

/* A camera's drag ended: it goes back where it was and the edit puts it where it is now. */
void Ed_CameraEnd(void) {
    w3cCamera_t *c = Ed_Camera(ed.sel.index), n;
    if (c->target[0] == edr.from[0] && c->target[1] == edr.from[1]) return;
    bool const ok = W3_CopyCamera(c, &n);
    memcpy(c->target, edr.from, 2 * sizeof(float));
    if (ok) Ed_Modify(LAYER_CAMERAS, (uint32_t)ed.sel.index, &n);
    else Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory");
}

/* A camera's eye: its distance from the target, up by the angle of attack and back against the rotation, as the game
 * sets a view from it (api_camera.h); z the target's. */
static void Ed_Eye(w3cCamera_t const *c, float z, float eye[3]) {
    float const a = c->aoa * (float)M_PI / 180, r = c->rotation * (float)M_PI / 180, flat = c->distance * cosf(a);
    eye[0] = c->target[0] - flat * cosf(r), eye[1] = c->target[1] - flat * sinf(r), eye[2] = z - c->distance * sinf(a);
}

/* Each camera's line from its target (the ground and its z offset) towards its eye, the selected one's white; the
 * target's marker is ed_view.c's. */
void Ed_DrawCameras(struct nk_command_buffer *out) {
    w3cFile_t const *w3c = Ed_Cameras();
    if (!w3c || !ed.layers[LAYER_CAMERAS]) return;
    FOR_LOOP(i, ARRAY_COUNT(w3c->cameras)) {
        w3cCamera_t const *c = &w3c->cameras[i];
        bool const sel = ed.sel.layer == LAYER_CAMERAS && ed.sel.index == (int32_t)i;
        struct nk_color const col = sel ? nk_rgba(255, 255, 255, 255) : nk_rgba(80, 200, 255, 200);
        float const z = ed.re->GetHeightAtPoint(c->target[0], c->target[1]) + c->zoffset;
        float eye[3];
        struct nk_vec2 a, b;
        Ed_Eye(c, z, eye);
        if (!Ed_Project(c->target[0], c->target[1], z, &a) || !Ed_Project(eye[0], eye[1], eye[2], &b)) continue;
        nk_stroke_line(out, a.x, a.y, b.x, b.y, ED_CAMERA_LINE, col);
    }
}

/* CameraPropsDialog for camera i: its name and values as fields, the preview off. */
void Ed_OpenCamera(uint32_t i) {
    w3cCamera_t *c = Ed_Camera((int32_t)i);
    snprintf(ed.name, sizeof(ed.name), "%s", c->name ? c->name : "");
    FOR_LOOP(k, ED_CAMERA_VALUES)
        snprintf(edr.vals[k], ED_FIELD, "%.2f", *Ed_Value(c, k)), memcpy(edr.shown[k], edr.vals[k], ED_FIELD);
    edr.layer = LAYER_CAMERAS, edr.edit = (int32_t)i, edr.preview = false, ed.dialog = DLG_CAMERA;
}

/* CameraPropsDialog's OK: a name another camera has, or of spaces only, keeps it up with World Editor's warning;
 * otherwise the fields are one edit, none when nothing changed. */
static void Ed_CameraOk(void) {
    w3cCamera_t *c = Ed_Camera(edr.edit), n;
    if (!Ed_NameOk(LAYER_CAMERAS, edr.edit, ed.name)) return;
    ed.dialog = DLG_NONE;
    n = *c, n.name = W3_StrDup(ed.name);
    FOR_LOOP(k, ED_CAMERA_VALUES) *Ed_Value(&n, k) = Ed_Number(k, *Ed_Value(c, k));
    if (!n.name) return Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory");
    if (Ed_SameCamera(&n, c)) return W3_ReleaseRecord(W3F_W3C, &n);
    Ed_Modify(LAYER_CAMERAS, (uint32_t)edr.edit, &n);
}

/* CameraPropsDialog as WorldEditLayout.txt places it: the name, then a row per value (CamValRowStart, CamValRowHeight
 * apart, each its label and field), the preview checkbox in the row after them, OK and Cancel. With the preview on,
 * the view is the camera the fields make. */
void Ed_CameraDialog(void) {
    struct nk_context *nk = ed.nk;
    edRect_t const d = edr.parts[CP_DLG], row = edr.parts[CP_ROW], lab = edr.parts[CP_LABEL];
    edRect_t const edit = edr.parts[CP_EDIT], snap = edr.parts[CP_SNAP];
    float const step = (float)edr.values[RV_ROW_H], lh = (float)ed.lay[LAY_LABEL].height;
    w3cCamera_t view = *Ed_Camera(edr.edit);
    bool const shown = Ed_DialogBegin("camera", edr.text[R_CAMERAPROPS], (float)d.w, (float)d.h);
    if (shown) {
        Ed_RegionLabel(CP_NAME_LABEL, 0, edr.text[R_CAMERA_NAME]);
        Ed_RegionPart(CP_NAME, 0), nk_edit_string_zero_terminated(nk, NK_EDIT_FIELD, ed.name, sizeof(ed.name), NULL);
        Ed_RegionLabel(CP_VALS_LABEL, 0, edr.text[R_CAMERA_VALUES]);
        FOR_LOOP(k, ED_CAMERA_VALUES) {
            float const x = (float)row.x, y = (float)row.y + k * step;
            cstring_t const text = edr.text[ed_camera_values[k].text];
            float v;
            Ed_Put(x + lab.x, y + lab.y, MAX((float)lab.w, Ed_TextWidth(text)), lab.h ? (float)lab.h : lh);
            nk_label(nk, text, NK_TEXT_LEFT);
            Ed_Put(x + edit.x, y + edit.y, (float)edit.w, (float)edit.h);
            nk_edit_string_zero_terminated(nk, NK_EDIT_FIELD, edr.vals[k], ED_FIELD, nk_filter_float);
            if (sscanf(edr.vals[k], "%f", &v) == 1) *Ed_Value(&view, k) = v; /* the preview: what the field shows */
        }
        nk_bool on = edr.preview;
        float const x = (float)(row.x + snap.x), y = (float)row.y + ED_CAMERA_VALUES * step + (float)snap.y;
        Ed_Put(x, y, MAX((float)d.w - 2 * x, Ed_TextWidth(edr.text[R_CAMERA_PREVIEW]) + ED_CHECK_W), lh);
        nk_checkbox_label(nk, edr.text[R_CAMERA_PREVIEW], &on);
        edr.preview = on;
        if (edr.preview) Ed_SetView(&view);
        int const hit = Ed_Buttons((float)d.w, (float)d.h, (edString_t[]){ S_OK, S_CANCEL }, 2);
        if (hit == 1) ed.dialog = DLG_NONE;
        else if (hit == 0) Ed_CameraOk();
    }
    Ed_DialogEnd(shown);
}
