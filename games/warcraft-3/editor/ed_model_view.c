/*
 * ed_model_view.c - a model turning in a rectangle of a window (ed_model_view.h, docs/editor/import-preview.md). The
 * editor draws its windows after the world (ed_main.c: the view, then EdGL_Render), and Nuklear's window background
 * would cover a model the renderer drew before it. So the widget leaves a marker image with an id no GL texture has,
 * and ed_gl.c, walking the draw commands in order, renders this view where the marker is: what Nuklear draws later (a
 * menu, a dialog, a toast) still covers the model. The model stands in its Stand animation at the world's origin and
 * turns; the camera frames its height, as the renderer's model bounds give it (GetEntityOverheadPosition).
 */
#include "ed_model_view.h"
#include "ed_assetcheck.h"
#include "ed_ownstr.h"
#include <math.h>

#define ED_MV_ID 0x7FFF0000u // a marker's texture id, + the slot; GL names count up from 1 and never reach it
#define ED_MV_SPIN 0.0006f   // radians a millisecond; the turntable's turn: a full turn in about ten seconds
#define ED_MV_FOV 40.0f      // degrees; the view's vertical field, a portrait's narrower than the map's 50
#define ED_MV_PITCH 290.0f   // degrees; the view angle about x, 270 - a camera's angle of attack (ed_view.c): AoA 340,
                             // 20 degrees down from the horizon; 340 was 70 degrees down, nearly from above
#define ED_MV_MIN 64.0f      // world units; the least height framed, so a flat model (a splat, a decal) still shows
#define ED_MV_ROOM 0.55f     // of the model's height: the radius of the sphere the camera frames around its middle; 0.8
                             // left a Footman a third of the square
#define ED_MV_NEAR 8.0f      // world units; the near plane, close enough for the smallest model framed
#define ED_MV_FAR 16.0f      // of the camera's distance: the far plane, past any model it frames

/* A view: its model as loaded for its path, and where the frame's widget put it. */
typedef struct {
    PATHSTR path;   /* the value the widget names, "": none loaded */
    model_t *model; /* NULL: the path does not load */
    struct nk_rect rect;
    uint32_t last;  /* ed.time of its last render: the particles' step */
} edMvView_t;

static edMvView_t edmv[ED_MV_SLOTS];
static cstring_t const ed_mv_keys[1] = { "OWWSTRING_MODELVIEW_BROKEN" };
static char ed_mv_broken[1][ED_MAX_STRING];

void Ed_ModelViewLoad(void) { Ed_OwnStrings(ed_mv_keys, 1, ed_mv_broken); }

/* A view's model for a path, loaded again when the path changes; NULL, logged by the renderer, when it does not load. */
static model_t *Ed_MvLoad(edMvView_t *v, cstring_t path) {
    PATHSTR file;
    modelInfo_t info;
    if (!strcmp(v->path, path)) return v->model;
    if (v->model) ed.re->ReleaseModel(v->model);
    snprintf(v->path, sizeof(v->path), "%s", path);
    Ed_AssetFile(path, strlen(path), file, sizeof(file));
    v->model = path[0] ? ed.re->LoadModel(file) : NULL;
    if (v->model && !ed.re->GetModelInfo(v->model, &info)) ed.re->ReleaseModel(v->model), v->model = NULL;
    return v->model;
}

bool Ed_ModelView(edMvSlot_t slot, cstring_t path, struct nk_rect r) {
    edMvView_t *v = &edmv[slot];
    struct nk_command_buffer *canvas = nk_window_get_canvas(ed.nk);
    if (!path[0] || (path[0] == '_' && !path[1])) return false; /* no model named: World Editor's "_" too */
    if (!Ed_MvLoad(v, path)) {
        struct nk_style const *st = &ed.nk->style;
        nk_draw_text(canvas, r, ed_mv_broken[0], (int)strlen(ed_mv_broken[0]), st->font, st->window.background, st->text.color);
        return false;
    }
    v->rect = r;
    struct nk_image const marker = nk_image_id((int)(ED_MV_ID + slot));
    nk_draw_image(canvas, r, &marker, nk_rgb(255, 255, 255));
    return true;
}

bool Ed_ModelViewMarker(uint32_t id) { return id >= ED_MV_ID && id < ED_MV_ID + ED_MV_SLOTS; }

void Ed_ModelViewForget(void) {
    FOR_LOOP(i, ED_MV_SLOTS) if (edmv[i].model) ed.re->ReleaseModel(edmv[i].model);
    memset(edmv, 0, sizeof(edmv));
}

/* A window rectangle as the renderer's: shares of the window, from its lower edge as GL counts. */
static rect_t Ed_MvRect(struct nk_rect r) {
    float const w = (float)MAX(ed.window.width, 1u), h = (float)MAX(ed.window.height, 1u);
    return (rect_t){ r.x / w, (h - r.y - r.h) / h, r.w / w, r.h / h };
}

void Ed_ModelViewRender(uint32_t id, struct nk_rect clip) {
    edMvView_t *v = &edmv[id - ED_MV_ID];
    struct nk_rect const r = v->rect;
    float const x0 = MAX(r.x, clip.x), y0 = MAX(r.y, clip.y), x1 = MIN(r.x + r.w, clip.x + clip.w), y1 = MIN(r.y + r.h, clip.y + clip.h);
    vec3_t top;
    mat4_t proj, look;
    if (!v->model || r.w < 1 || r.h < 1 || x1 <= x0 || y1 <= y0) return; /* scrolled out of its window */
    renderEntity_t e = { .model = v->model, .scale = 1.0f, .angle = (float)ed.time * ED_MV_SPIN, .instance_id = (uintptr_t)v,
                         .flags = RF_NO_SHADOW | RF_NO_FOGOFWAR | RF_PORTRAIT_LIGHTING };
    ed.re->SetEntityAnimFrame(v->model, "stand", &e);
    float const height = MAX(ed.re->GetEntityOverheadPosition(&e, &top) ? top.z : 0, ED_MV_MIN);
    float const dist = height * ED_MV_ROOM / sinf(ED_MV_FOV * (float)M_PI / 360.0f);
    vec3_t const target = { 0, 0, height * 0.5f };
    quaternion_t const quat = Quaternion_fromEuler(&(vec3_t){ ED_MV_PITCH, 0, 0 }, ROTATE_ZYX);
    viewDef_t view = { .target = target, .viewport = Ed_MvRect(r), .scissor = Ed_MvRect(nk_rect(x0, y0, x1 - x0, y1 - y0)),
                       .time = ed.time, .deltaTime = v->last && ed.time > v->last ? ed.time - v->last : 0,
                       .num_entities = 1, .entities = &e, .waterBaseColor = { 1.0f, 1.0f, 1.0f, 1.0f },
                       .rdflags = RDF_NOWORLDMODEL | RDF_NOFOG | RDF_NOFRUSTUMCULL | RDF_ISOLATED_PARTICLES };
    Matrix4_perspective(&proj, ED_MV_FOV, r.w / r.h, ED_MV_NEAR, dist * ED_MV_FAR);
    Matrix4_fromViewQuat(&target, &quat, dist, &look);
    Matrix4_multiply(&proj, &look, &view.viewProjectionMatrix);
    Matrix4_identity(&view.lightMatrix), Matrix4_identity(&view.textureMatrix);
    v->last = ed.time;
    ed.re->RenderFrame(&view);
}
