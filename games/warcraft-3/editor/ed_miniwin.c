/*
 * ed_miniwin.c - the minimap window (docs/editor/minimap-window.md). World Editor's Window menu has a Minimap window
 * (WESTRING_MENU_MINIMAP) with the view's outline, where a click moves the camera; the editor had no overview at all.
 * The picture is the one a changed map is saved with (w3_minimap.c, ed_minimap.c), built when a map opens and again
 * when the history moved (an edit, an undo, a redo), never per frame, and handed to Nuklear's device as a texture.
 * TODO: World Editor 1.29.2's window floats, is sized by hand and is switched in its Window menu, which this editor
 * does not have yet; here it sits in the lower left corner and its title bar's button folds it away. Not compared.
 */
#include "ed_miniwin.h"
#include "ed_workspace.h"
#include "ed_minimap.h"
#include "ed_control.h"
#include "ed_outliner.h"
#include <math.h>
#include <stdlib.h>

#define ED_MINI_LINE 1.5f // pixels; the view outline's thickness

static struct nk_color const ed_mini_view = { 255, 255, 255, 255 }, ed_mini_back = { 0, 0, 0, 255 };

/* The window's state: its title, the texture with the picture (0 before the first), whether that shows the open map,
 * how often it was built, and what it was built from: the map, how many edits were applied and the last of them. */
static struct {
    char title[ED_MAX_STRING];
    uint32_t tex, builds;
    bool ok, folded; /* folded: by Ed_MiniWindow, for want of room, not by the title bar's button */
    struct {
        PATHSTR path;
        void const *w3e;
        uint32_t done;
        edCmd_t top;
    } from;
} edm;

void Ed_LoadMiniWin(stbIniCache_t const *ini) { Ed_Resolve(ini, "WESTRING_MENU_MINIMAP", edm.title); }
uint32_t Ed_MiniBuilds(void) { return edm.builds; }

/* Whether the document is no longer what the picture was built from; it is remembered as that then. A stroke or a
 * drag still going on has not moved the history: the picture follows when it ends. */
static bool Ed_MiniStale(void) {
    edDoc_t const *d = &ed.doc;
    edCmd_t const *top = d->done ? &d->history[d->done - 1] : NULL;
    if (edm.from.w3e == d->w3e && edm.from.done == d->done && !strcmp(edm.from.path, d->path) &&
        (!top || !memcmp(&edm.from.top, top, sizeof(*top))))
        return false;
    edm.from.w3e = d->w3e, edm.from.done = d->done;
    snprintf(edm.from.path, sizeof(edm.from.path), "%s", d->path);
    if (top) edm.from.top = *top;
    return true;
}

/* The open map's minimap into the texture; a map it cannot be built for (logged) shows none. */
static void Ed_MiniBuild(void) {
    edDoc_t const *doc = &ed.doc;
    w3MinimapTables_t *tables = doc->w3i ? Ed_MinimapTables() : NULL;
    w3Minimap_t in = { .w3e = doc->w3e, .w3i = doc->w3i, .doo = doc->place[LAYER_DOODADS],
                       .units = doc->place[LAYER_UNITS] };
    w3Image_t *img = NULL;
    if (tables) W3_MinimapFor(tables, &in, doc->path), img = W3_BuildMinimap(&in);
    if (!img) fprintf(stderr, "editor: %s shows no minimap: %s\n", doc->path,
                      !doc->w3i ? "its war3map.w3i is kept as read, so its margins are not known"
                      : !tables ? "the game data lacks a table it is built from" : "its picture does not build");
    if (img) edm.tex = EdGL_Picture(edm.tex, img->rgba, img->width, img->height);
    edm.ok = img != NULL, edm.builds++;
    free(img);
}

bool Ed_MiniView(float pts[8]) {
    static float const corner[4][2] = { { -1, 1 }, { 1, 1 }, { 1, -1 }, { -1, -1 } }; /* in the view's clip space */
    mat4_t inv;
    if (!ed.doc.open || !ed.doc.w3i) return false;
    float const ground = ed.re->GetHeightAtPoint(ed.cam.pos.x, ed.cam.pos.y);
    Matrix4_inverse(&ed.view.viewProjectionMatrix, &inv);
    FOR_LOOP(i, 4) {
        vec3_t const a = Matrix4_multiply_vector3(&inv, &(vec3_t){ corner[i][0], corner[i][1], -1 });
        vec3_t const b = Matrix4_multiply_vector3(&inv, &(vec3_t){ corner[i][0], corner[i][1], 1 });
        /* down the corner's ray to the ground's height at the camera's target; a ray that never comes down ends at
         * the far plane */
        float const t = b.z < a.z ? MIN((a.z - ground) / (a.z - b.z), 1.0f) : 1.0f;
        float const at[2] = { a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t };
        if (!W3_MinimapPoint(ed.doc.w3e, ed.doc.w3i, at, &pts[2 * i])) return false;
    }
    return true;
}

/* The picture in its square, the view's outline cut to it, and the camera's target where the button is held on it:
 * a press that began on the picture keeps moving the camera while it is held, also past the picture's edge. */
static void Ed_MiniPicture(struct nk_rect at, bool input) {
    struct nk_command_buffer *out = nk_window_get_canvas(ed.nk);
    struct nk_input const *in = &ed.nk->input;
    struct nk_rect const clip = out->clip;
    float const k = at.w / W3_MINIMAP_SIZE;
    float pts[8], map[4], world[2];
    nk_fill_rect(out, at, 0, ed_mini_back);
    if (!edm.ok) return;
    struct nk_image const img = nk_image_id((int)edm.tex);
    nk_draw_image(out, at, &img, nk_rgba(255, 255, 255, 255));
    if (input && nk_input_has_mouse_click_down_in_rect(in, NK_BUTTON_LEFT, at, nk_true)) {
        float const px[2] = { (in->mouse.pos.x - at.x) / k, (in->mouse.pos.y - at.y) / k };
        Ed_MapRect(map);
        if (W3_MinimapWorld(ed.doc.w3e, ed.doc.w3i, px, world))
            ed.cam.pos = (vec2_t){ MAX(map[0], MIN(world[0], map[2])), MAX(map[1], MIN(world[1], map[3])) };
    }
    if (!Ed_MiniView(pts)) return;
    FOR_LOOP(i, 4) pts[2 * i] = at.x + pts[2 * i] * k, pts[2 * i + 1] = at.y + pts[2 * i + 1] * k;
    nk_push_scissor(out, at);
    nk_stroke_polygon(out, pts, 4, ED_MINI_LINE, ed_mini_view);
    nk_push_scissor(out, clip);
}

/* The window's title, insets and the gap under the picture: its height less the picture's side. */
static float Ed_MiniChrome(void) {
    struct nk_style_window const *s = &ed.nk->style.window;
    return Ed_TitleH() + 2 * s->padding.y + 2 * s->border + s->spacing.y;
}

/* In a short Left Dock (a 1280x720 window at 150%) the full picture and the Outliner did not both fit: the Outliner
 * ran under the Minimap and showed two and a half rows (#1343). The Outliner keeps its rows; the picture gives way. */
float Ed_MiniSide(void) {
    edpDock_t const *d = Ed_WorkspaceDock();
    if (!d->left_open || d->rects.left.w <= 0) return ED_MINI_SIDE; /* in the window's corner, over the map */
    float const room = d->rects.left.h - EDP_TABBAR_H - Ed_OutlinerMinHeight() - Ed_MiniChrome();
    return room >= ED_MINI_SIDE ? ED_MINI_SIDE : room >= ED_MINI_MIN ? floorf(room) : 0.0f;
}

float Ed_MiniHeight(void) {
    bool const folded = nk_window_find(ed.nk, "minimap") && nk_window_is_collapsed(ed.nk, "minimap");
    return folded || !Ed_MiniSide() ? Ed_TitleH() : Ed_MiniSide() + Ed_MiniChrome();
}

void Ed_MiniWindow(void) {
    struct nk_context *nk = ed.nk;
    struct nk_style_window const *s = &nk->style.window;
    float const w = ED_MINI_SIDE + 2 * s->padding.x + 2 * s->border, pic = Ed_MiniSide();
    nk_flags const flags = NK_WINDOW_TITLE | NK_WINDOW_MINIMIZABLE | Ed_BarFlags(); /* flush in the Left Dock */
    struct nk_rect at;
    if (!ed.doc.open) return;
    if (Ed_MiniStale()) Ed_MiniBuild();
    /* no room for the smallest picture: the window folds to its title, and opens again once there is room, unless
     * the title bar's button folded it */
    if (!pic != edm.folded && nk_window_find(nk, "minimap"))
        nk_window_collapse(nk, "minimap", pic ? NK_MAXIMIZED : NK_MINIMIZED), edm.folded = !pic;
    struct nk_rect const r = Ed_WorkspaceMinimapRect(w, Ed_MiniHeight());
    if (nk_begin_titled(nk, "minimap", edm.title, r, flags)) {
        nk_layout_row_dynamic(nk, pic, 1);
        /* the window takes the dock's width; the picture keeps its side, centred in the row */
        if (nk_widget(&at, nk) != NK_WIDGET_INVALID) {
            float const side = MIN(at.w, pic);
            Ed_MiniPicture(nk_rect(at.x + (at.w - side) * 0.5f, at.y, side, at.h), !(flags & NK_WINDOW_NO_INPUT));
        }
    }
    nk_end(nk);
}
