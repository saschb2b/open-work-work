/*
 * ed_control.c - scripted control in world units (docs/editor/scripted-control.md): the console commands only the
 * editor answers, because only it knows the view. ed_camera puts the camera's target on a world point, ed_point the
 * pointer on the ground over one, ed_stroke presses over one point, moves through the others a frame at a time and
 * lets go over the last, ed_place places the palette's chosen object at exactly a world point, which no pixel reaches,
 * and ed_state prints what a script checks between its steps. The pointer commands hand their
 * pixels to the host's own (client/cl_editor_input.c) through the command buffer, ahead of the script's next line, so
 * the editor gets their events as it gets a hand's. A point off the map, off the window or under a window part is an
 * error, logged, and nothing moves.
 */
#include "ed_control.h"
#include "ed_ai.h"
#include "ed_choose.h"
#include "ed_object_find.h"
#include "ed_region.h"
#include "ed_select.h"
#include "ed_clip.h"
#include "ed_brushsize.h"
#include "ed_sym.h"
#include "ed_mapcheck.h"
#include "ed_unit.h"
#include <math.h>
#include <stdarg.h>
#include <stdlib.h>

#define ED_MAX_POINTS 31 // world points one ed_stroke takes: the console's 64 arguments (common/cmd.c) hold the
                         // command's name and 31 pairs
#define ED_STATE_LINE 2304 // bytes; ed_state's line: its fields, the map's path and the status bar's error in 1024,
                           // then the Object Editor's keys with a field's value (W3O_MAX_VALUE, 1024)

static void Ed_Camera_f(void);
static void Ed_Point_f(void);
static void Ed_Stroke_f(void);
static void Ed_Place_f(void);
static void Ed_State_f(void);
static void Ed_Quit_f(void);

static struct {
    cstring_t name;
    void (*func)(void);
} const ed_commands[] = {
    { "ed_camera", Ed_Camera_f },
    { "ed_point", Ed_Point_f },
    { "ed_stroke", Ed_Stroke_f },
    { "ed_place", Ed_Place_f },
    { "ed_choose", Ed_Choose_f },
    { "ed_state", Ed_State_f },
    { "quit", Ed_Quit_f },
};

/* ed_state's names, which a script compares: identifiers, not World Editor's texts, which follow the install's
 * language. The brushes in edBrush_t's order, the palettes in edPaletteKind_t's, the View layers in edLayer_t's. */
static cstring_t const ed_brush_names[] = {
    "raise", "lower", "plateau", "noise", "smooth",
    "tile", "blight", "boundary", "unboundary",
    "dectwo", "decone", "samelevel", "incone", "inctwo",
    "deepwater", "shallowwater", "ramp",
};
static cstring_t const ed_palette_names[] = { "terrain", "doodads", "units", "regions", "cameras" };
static cstring_t const ed_layer_names[] = { "doodads", "units", "pathing", "regions", "cameras" };

_Static_assert(sizeof(ed_brush_names) / sizeof(*ed_brush_names) == BRUSH_COUNT, "a name for every brush");
/* PALETTE_COUNT, not the last palette's number: the table stopped at "units" when the Region and Camera palettes
 * came, and ed_state with one of them shown read a name from past its end (a crash). */
_Static_assert(sizeof(ed_palette_names) / sizeof(*ed_palette_names) == PALETTE_COUNT, "a name for every palette");
_Static_assert(sizeof(ed_layer_names) / sizeof(*ed_layer_names) == LAYER_COUNT, "a name for every layer");

/* The running command's arguments, count numbers; false (logged with the usage) when they are not. */
static bool Ed_Numbers(uint32_t count, float *out, cstring_t usage) {
    bool ok = (uint32_t)ed.ei.Argc() == count + 1;
    for (uint32_t i = 0; ok && i < count; i++) {
        char *end;
        cstring_t const arg = ed.ei.Argv((int)i + 1);
        out[i] = strtof(arg, &end);
        ok = *arg && !*end && isfinite(out[i]);
    }
    if (!ok) fprintf(stderr, "editor: error: usage: %s\n", usage);
    return ok;
}

static bool Ed_NeedMap(cstring_t cmd) {
    if (!ed.doc.open) fprintf(stderr, "editor: error: %s: no map is open\n", cmd);
    return ed.doc.open;
}

static bool Ed_OnMap(cstring_t cmd, float x, float y) {
    float r[4];
    Ed_MapRect(r);
    if (x >= r[0] && x <= r[2] && y >= r[1] && y <= r[3]) return true;
    fprintf(stderr, "editor: error: %s %g %g is off the map, %g %g to %g %g\n", cmd, x, y, r[0], r[1], r[2], r[3]);
    return false;
}

static bool Ed_InRect(struct nk_rect const *r, float x, float y) {
    return x >= r->x && y >= r->y && x < r->x + r->w && y < r->y + r->h;
}

/* The window part (menu bar, toolbar, palette, status bar, a dialog, an open menu) a pixel is under in the last frame,
 * as ed_main.c's Ed_OverUI finds it for the pointer; NULL over the map. */
static cstring_t Ed_PartAt(float x, float y) {
    for (struct nk_window const *w = ed.nk->begin; w; w = w->next) {
        if (w->flags & (NK_WINDOW_HIDDEN | NK_WINDOW_BACKGROUND)) continue;
        if (Ed_InRect(&w->bounds, x, y) || (w->popup.active && w->popup.win && Ed_InRect(&w->popup.win->bounds, x, y)))
            return w->name_string;
    }
    return NULL;
}

/* The window pixel over the ground at world x, y in the last frame's view, and the ground point the editor picks
 * there again (its own click's); false (logged) for a point off the map, off the window or under a window part. The
 * projection and the window parts are in editor pixels, the commands' pixels the window's (ed.scale apart). */
static bool Ed_Pixel(cstring_t cmd, float x, float y, int px[2], vec3_t *back) {
    struct nk_vec2 p = { 0, 0 };
    if (!Ed_OnMap(cmd, x, y)) return false;
    bool const ahead = Ed_Project(x, y, ed.re->GetHeightAtPoint(x, y), &p);
    px[0] = (int)lroundf(p.x * ed.scale), px[1] = (int)lroundf(p.y * ed.scale);
    if (!ahead || p.x < 0 || p.y < 0 || p.x >= ed.window.width || p.y >= ed.window.height) {
        fprintf(stderr, "editor: error: %s %g %g is off the window: ed_camera brings it in\n", cmd, x, y);
        return false;
    }
    cstring_t const part = Ed_PartAt(p.x, p.y);
    if (part) {
        fprintf(stderr, "editor: error: %s %g %g is pixel %d %d, under the %s window\n", cmd, x, y, px[0], px[1], part);
        return false;
    }
    if (ed.re->TraceLocation(&ed.view, (float)px[0], (float)px[1], back)) return true;
    fprintf(stderr, "editor: error: %s %g %g: pixel %d %d finds no ground\n", cmd, x, y, px[0], px[1]);
    return false;
}

/* ed_camera x y [distance]: the camera's target on a world point of the map, at a distance the wheel's zoom takes (its
 * own when left out). The rest of the script waits a frame, whose view is built from it. */
static void Ed_Camera_f(void) {
    float a[3] = { 0, 0, ed.cam.dist };
    uint32_t const n = ed.ei.Argc() == 3 ? 2 : 3;
    if (!Ed_Numbers(n, a, "ed_camera x y [distance]") || !Ed_NeedMap("ed_camera")) return;
    if (!Ed_OnMap("ed_camera", a[0], a[1]) || !Ed_SetCamera(a[0], a[1], a[2])) return;
    ed.ei.InsertText("wait");
    fprintf(stderr, "editor: ed_camera %g %g %g\n", a[0], a[1], a[2]);
}

/* ed_point x y: the pointer onto the ground over a world point, through the host's ed_move. */
static void Ed_Point_f(void) {
    float w[2];
    int px[2];
    vec3_t back;
    char line[ED_STROKE_LINE];
    if (!Ed_Numbers(2, w, "ed_point x y") || !Ed_NeedMap("ed_point") || !Ed_Pixel("ed_point", w[0], w[1], px, &back))
        return;
    snprintf(line, sizeof(line), "ed_move %d %d", px[0], px[1]);
    ed.ei.InsertText(line);
    fprintf(stderr, "editor: ed_point %g %g: pixel %d %d over %.0f %.0f\n", w[0], w[1], px[0], px[1], back.x, back.y);
}

/* One more line of the stroke's steps: the pointer to px unless the last move went there; false (logged) past
 * ED_STROKE_MOVES. */
static bool Ed_StrokeMove(char *text, size_t *len, int const px[2], int last[2], uint32_t *moves) {
    if (px[0] == last[0] && px[1] == last[1]) return true;
    if (++*moves > ED_STROKE_MOVES) {
        fprintf(stderr, "editor: error: ed_stroke: a path of more than %d pointer moves; split it\n", ED_STROKE_MOVES);
        return false;
    }
    *len += (size_t)snprintf(text + *len, ED_STROKE_LINE, "ed_move %d %d\n", px[0], px[1]);
    last[0] = px[0], last[1] = px[1];
    return true;
}

/* The stroke's steps for the host: the pointer to the first point, the left button down, the pointer along each
 * segment at most ED_STROKE_STEP at a time, the button up. False (logged) when a point of the path is not on the map
 * in the window. */
static bool Ed_StrokeText(float const *pts, uint32_t count, char *text, uint32_t *moves) {
    int px[2], last[2] = { -1, -1 };
    size_t len = 0;
    vec3_t back;
    if (!Ed_Pixel("ed_stroke", pts[0], pts[1], px, &back) || !Ed_StrokeMove(text, &len, px, last, moves)) return false;
    len += (size_t)snprintf(text + len, ED_STROKE_LINE, "ed_press left\n");
    for (uint32_t i = 1; i < count; i++) {
        float const *a = &pts[(i - 1) * 2], *b = &pts[i * 2];
        uint32_t const steps = MAX(1u, (uint32_t)ceilf(hypotf(b[0] - a[0], b[1] - a[1]) / ED_STROKE_STEP));
        for (uint32_t k = 1; k <= steps; k++) {
            float const t = (float)k / (float)steps, x = a[0] + (b[0] - a[0]) * t, y = a[1] + (b[1] - a[1]) * t;
            if (!Ed_Pixel("ed_stroke", x, y, px, &back) || !Ed_StrokeMove(text, &len, px, last, moves)) return false;
        }
    }
    snprintf(text + len, ED_STROKE_LINE, "ed_release left");
    return true;
}

/* ed_stroke x0 y0 [x1 y1 ...]: the left button pressed over the first world point, the pointer moved along the path
 * and let go over the last: a brush paints along it, a placement under the press is dragged, a press on empty ground
 * with no tool pans the view (and the later points miss). The whole path is checked before anything is pressed. */
static void Ed_Stroke_f(void) {
    float pts[ED_MAX_POINTS * 2];
    uint32_t const count = MAX(1, MIN((uint32_t)(ed.ei.Argc() - 1) / 2, ED_MAX_POINTS)); /* odd or too many: usage */
    uint32_t moves = 0;
    if (!Ed_Numbers(count * 2, pts, "ed_stroke x0 y0 [x1 y1 ...], 31 points at most") || !Ed_NeedMap("ed_stroke"))
        return;
    char *text = malloc((ED_STROKE_MOVES + 2) * ED_STROKE_LINE);
    if (!text) {
        Ed_Fail(S_ERROR_SYSTEM, "", "out of memory for ed_stroke's steps");
        return;
    }
    if (Ed_StrokeText(pts, count, text, &moves)) {
        ed.ei.InsertText(text);
        fprintf(stderr, "editor: ed_stroke %u points, %u pointer moves\n", count, moves);
    }
    free(text);
}

/* ed_place x y: the object chosen in the Doodad or Unit palette placed at exactly a world point, as a click there
 * places it but without a pixel between: the pointer picks the ground under a pixel's middle, which at any zoom is a
 * fraction of a unit off the point a script means (a hero at y 2816.1 for 2816). World Editor 1.29.2 has no such way,
 * its Unit Properties dialog holds no position; this is a script's, not a window's. The placement keeps World Editor's
 * rules: a building, a start location and a doodad with a pathing texture go on its grid (W3_PutOnGrid), so the line
 * logs where the object stands. The point need not be in view. A third number is the placement's facing in degrees,
 * which it takes in the same edit over World Editor's own (a unit's random one, a building's BuildingAngle, a doodad's
 * fixedRot), kept as the properties dialogs keep a rotation (W3_Radians); a start location takes none. */
static void Ed_Place_f(void) {
    float w[3] = { 0, 0, 0 };
    bool const turned = ed.ei.Argc() == 4;
    if (!Ed_Numbers(turned ? 3 : 2, w, "ed_place x y [facing]") || !Ed_NeedMap("ed_place")) return;
    float const turn = W3_Radians(w[2]), *facing = turned ? &turn : NULL;
    edLayer_t const layer = edd.object >= 0 ? LAYER_DOODADS : LAYER_UNITS;
    if (!Ed_OnMap("ed_place", w[0], w[1])) return;
    if (ed.dialog != DLG_NONE || (edd.object < 0 && edu.object < 0)) {
        fprintf(stderr, "editor: error: ed_place: choose an object in the Doodad or Unit palette first, no dialog up\n");
        return;
    }
    if (turned && layer == LAYER_UNITS && edu.objects[edu.object].kind == W3_UK_START) {
        fprintf(stderr, "editor: error: ed_place: a start location takes no facing\n");
        return;
    }
    if (!(layer == LAYER_DOODADS ? Ed_PlaceTurned(w[0], w[1], facing) : Ed_UnitPlaceTurned(w[0], w[1], facing))) {
        fprintf(stderr, "editor: error: ed_place %g %g placed nothing\n", w[0], w[1]);
        return;
    }
    edCmd_t const *cmd = Ed_UndoCmd(); /* the placement, or the move of the player's start location */
    float const *pos = cmd && cmd->layer == layer ? Ed_Pos(layer, cmd->index) : w; /* none: it stood there already */
    ed.ei.InsertText("wait");
    if (!turned) fprintf(stderr, "editor: ed_place %g %g: at %.9g %.9g\n", w[0], w[1], pos[0], pos[1]);
    else fprintf(stderr, "editor: ed_place %g %g %g: at %.9g %.9g facing %g\n", w[0], w[1], w[2], pos[0], pos[1], RAD2DEG(turn));
}

/* One more key=value of ed_state's line. */
static void Ed_Add(char *out, size_t size, size_t *n, cstring_t fmt, ...) {
    va_list args;
    if (*n >= size) return;
    va_start(args, fmt);
    *n += (size_t)vsnprintf(out + *n, size - *n, fmt, args);
    va_end(args);
}

/* A four-character id (a tile, a cliff type, an object type) as its letters. */
static cstring_t Ed_Id(uint32_t id, char out[5]) { return memcpy(out, &id, 4), out[4] = '\0', out; }

/* The chosen object a click places, its id, and for a unit its owner's player number; "region" with the Region
 * palette's Add chosen (a drag draws one); "none" when there is none, as with the Camera palette, whose Create Camera
 * is a button and arms nothing. */
static void Ed_AddObject(char *out, size_t size, size_t *n) {
    char id[5];
    if (edd.palette == PALETTE_DOODADS && edd.object >= 0)
        Ed_Add(out, size, n, " object=%s", Ed_Id(edd.objects[edd.object].row->id, id));
    else if (edd.palette == PALETTE_UNITS && edu.object >= 0) {
        uint32_t const owner = edu.num_owners ? edu.owners[edu.owner].value : 0;
        Ed_Add(out, size, n, " object=%s owner=%u", Ed_Id(edu.objects[edu.object].b.value, id), owner);
    } else Ed_Add(out, size, n, " object=%s", edd.palette == PALETTE_REGIONS && edr.add ? "region" : "none");
}

/* What a script checks between its steps, on one line of key=value pairs (docs/editor/scripted-control.md): the
 * map, the dialog up and the window with the keyboard, the palette and its choice, the selection, the View layers,
 * the window, the pointer and the ground under it, the counts, the history and the status bar's error; while the
 * Object Editor is open, its tab, object and field after them (Ed_ObjState). */
void Ed_StateLine(char *out, size_t size) {
    size_t n = 0;
    char id[5];
    struct nk_vec2 const at = ed.nk->input.mouse.pos;
    vec3_t ground;
    edList_t const *doodads = Ed_List(LAYER_DOODADS), *units = Ed_List(LAYER_UNITS);
    edList_t const *regions = Ed_List(LAYER_REGIONS), *cameras = Ed_List(LAYER_CAMERAS);
    cstring_t const focus = ed.nk->active ? ed.nk->active->name_string : "none";
    cstring_t const brush = ed.brush.tool >= 0 ? ed_brush_names[ed.brush.tool] : "none";
    out[0] = '\0';
    Ed_Add(out, size, &n, "map=%s changed=%d", ed.doc.open ? ed.doc.path : "none", ed.doc.open && Ed_Dirty());
    Ed_Add(out, size, &n, " dialog=%s focus=%s", ed.dialog != DLG_NONE ? focus : "none", focus);
    Ed_Add(out, size, &n, " palette=%s brush=%s", ed_palette_names[edd.palette], brush);
    if (ed.brush.tool == BRUSH_TILE && ed.brush.ground < ed.pal[PAL_TEXTURE].count)
        Ed_Add(out, size, &n, " tile=%s", Ed_Id(ed.pal[PAL_TEXTURE].rows[ed.brush.ground].value, id));
    if (ed.brush.cliff < ed.pal[PAL_CLIFFTYPE].count)
        Ed_Add(out, size, &n, " cliff=%s", Ed_Id(ed.pal[PAL_CLIFFTYPE].rows[ed.brush.cliff].value, id));
    Ed_Add(out, size, &n, " shape=%u size=%u", ed.brush.shape, ed.brush.size);
    Ed_AddObject(out, size, &n);
    if (ed.sel.index >= 0) Ed_Add(out, size, &n, " selected=%s:%d", ed_layer_names[ed.sel.layer], ed.sel.index);
    else Ed_Add(out, size, &n, " selected=none");
    Ed_Add(out, size, &n, " selection=%u clipboard=%u paste=%u", Ed_SelCount(), Ed_ClipCount(), Ed_ClipPasting());
    Ed_Add(out, size, &n, " view=");
    for (uint32_t i = 0, any = 0; i < LAYER_COUNT; i++)
        if (ed.layers[i]) Ed_Add(out, size, &n, "%s%s", any++ ? "," : "", ed_layer_names[i]);
    size2_t const px = ed.re->GetWindowSize(); /* the window's pixels, as ed_move and ed_click take them */
    Ed_Add(out, size, &n, " window=%ux%u scale=%g", px.width, px.height, ed.scale);
    Ed_Add(out, size, &n, " pointer=%d,%d", (int)lroundf(at.x * ed.scale), (int)lroundf(at.y * ed.scale));
    if (ed.doc.open && ed.over_map && Ed_Trace(at.x, at.y, &ground))
        Ed_Add(out, size, &n, " ground=%.1f,%.1f", ground.x, ground.y);
    else Ed_Add(out, size, &n, " ground=none");
    Ed_Add(out, size, &n, " doodads=%u", doodads ? ARRAY_COUNT(doodads->recs) : 0);
    Ed_Add(out, size, &n, " units=%u", units ? ARRAY_COUNT(units->recs) : 0);
    Ed_Add(out, size, &n, " regions=%u", regions ? ARRAY_COUNT(regions->recs) : 0);
    Ed_Add(out, size, &n, " cameras=%u", cameras ? ARRAY_COUNT(cameras->recs) : 0);
    Ed_Add(out, size, &n, " history=%u/%u status=\"%s\"", ed.doc.done, ed.doc.count, ed.status);
    if (n < size) n += Ed_ObjState(out + n, size - n);
    if (n < size) Ed_TrigState(out + n, size - n);
}

/* ed_state: the state on one log line (and to an active AI bridge request). */
static void Ed_State_f(void) {
    char line[ED_STATE_LINE];
    Ed_StateLine(line, sizeof(line));
    fprintf(stderr, "editor: state %s\n", line);
    ed.ei.Reply(line);
}

/* quit: the editor ends, as the game's quit ends a game: without the save-changes question, the changes dropped and
 * logged. A script's last line (tools/oww.py shot editor:MAP --do) works on a copy of the map; before, the editor had
 * no quit, the run waited out its timeout and reported a failure (#1781). Closing the window still asks. */
static void Ed_Quit_f(void) {
    if (Ed_Dirty()) fprintf(stderr, "editor: quit: the unsaved changes to %s are dropped\n", ed.doc.path);
    ed.quit = true;
}

void Ed_ControlInit(void) {
    FOR_LOOP(i, sizeof(ed_commands) / sizeof(*ed_commands)) ed.ei.AddCommand(ed_commands[i].name, ed_commands[i].func);
    Ed_AIInit();
    Ed_SymInit(), Ed_BrushSizeInit(), Ed_MapCheckInit(); /* after World Editor's strings, which name their Command Palette rows */
}

void Ed_ControlShutdown(void) {
    Ed_AIShutdown();
    Ed_SymShutdown(), Ed_MapCheckShutdown();
    FOR_LOOP(i, sizeof(ed_commands) / sizeof(*ed_commands)) ed.ei.RemoveCommand(ed_commands[i].name);
}
