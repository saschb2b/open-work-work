/*
 * ed_select.c - the selection (docs/editor/selection.md). ed.sel names one object, as before; around it this file
 * keeps the set of selected doodads and units, a flag per record of the two lists. A click selects one, Shift adds or
 * takes out, a left drag from bare ground draws a rectangle that selects what stands in it, Select All takes a layer;
 * a drag on a selected object moves the whole set and Delete removes it, each as one edit (ed_group.c).
 *
 * How it shows: a selected doodad or unit drawn as its model has the game's selection circle on the ground
 * (ed_models.c's RF_SELECTED), which a tree's crown or a building hides; the box here is an overlay, drawn after the
 * map, so nothing hides it. A placement without a model keeps its larger white marker (ed_view.c).
 */
#include "ed_select.h"
#include "ed_clipterrain.h"
#include "ed_doodad.h"
#include "ed_group.h"
#include "ed_height.h"
#include "ed_models.h"
#include "ed_objprops.h"
#include <math.h>
#include <stdlib.h>

static struct nk_color const ed_sel_color = { 255, 255, 255, 255 }; /* the selected marker's and region's white */

/* The set. on[layer][index] is 1 for a selected record; the flags hold while valid, the lists are as long as size and
 * ed.sel is one of them (or, a region, a camera or nothing, the set is empty). Code that only knows ed.sel keeps
 * working: once it names another object, or an edit changed a list (Ed_SelStale), the set is that one object again.
 * from: where each selected record stood when a drag began, x, y and z, in the set's order (doodads, then units). */
static struct {
    uint8_t *on[ED_SEL_LAYERS];
    uint32_t size[ED_SEL_LAYERS], count;
    bool valid, crowded;
    ARRAY(float, from);
    struct nk_vec2 anchor; /* DRAG_SELECT: where the button went down */
    bool add;              /* DRAG_SELECT: Shift was held, the rectangle adds to the set */
} eds;

static uint32_t Ed_SelRecords(edLayer_t layer) {
    edList_t const *list = ed.doc.open ? Ed_List(layer) : NULL;
    return list ? ARRAY_COUNT(list->recs) : 0;
}

static bool Ed_SelMain(void) { return ed.doc.open && ed.sel.index >= 0 && ed.sel.layer < ED_SEL_LAYERS; }

/* The flags made to fit ed.sel and the lists, when they do not: the set is then ed.sel alone. */
static void Ed_SelSync(void) {
    bool fits = eds.valid;
    FOR_LOOP(l, ED_SEL_LAYERS) fits = fits && eds.size[l] == Ed_SelRecords(l);
    if (fits && Ed_SelMain()) fits = (uint32_t)ed.sel.index < eds.size[ed.sel.layer] && eds.on[ed.sel.layer][ed.sel.index];
    else if (fits) fits = !eds.count;
    if (fits) return;
    eds.count = 0, eds.valid = true;
    FOR_LOOP(l, ED_SEL_LAYERS) {
        uint32_t const n = Ed_SelRecords(l);
        uint8_t *on = n ? realloc(eds.on[l], n) : eds.on[l];
        if (n && !on) fprintf(stderr, "editor: out of memory for the selection of %u objects\n", n);
        eds.on[l] = on ? on : eds.on[l], eds.size[l] = on ? n : 0;
        if (eds.size[l]) memset(eds.on[l], 0, eds.size[l]);
    }
    if (Ed_SelMain() && (uint32_t)ed.sel.index < eds.size[ed.sel.layer]) eds.on[ed.sel.layer][ed.sel.index] = 1, eds.count = 1;
}

/* An edit changed a list (ed_doc.c's Ed_Apply): the flags no longer name the records they did. */
void Ed_SelStale(void) { eds.valid = false; }

/* Whether a record is selected; a region or a camera is when ed.sel names it. */
bool Ed_Selected(edLayer_t layer, uint32_t index) {
    if (layer >= ED_SEL_LAYERS) return ed.sel.layer == layer && ed.sel.index == (int32_t)index;
    Ed_SelSync();
    return index < eds.size[layer] && eds.on[layer][index];
}

/* The selected doodads and units; a selected region or camera is not counted. */
uint32_t Ed_SelCount(void) { return Ed_SelSync(), eds.count; }

void Ed_SelNone(void) { ed.sel.index = -1, eds.valid = false, Ed_ClipTerrNone(); }

/* One more doodad or unit in the set, which becomes its main object. */
void Ed_SelAdd(edPick_t pick) {
    if (!Ed_SelMain()) Ed_SelNone(); /* a region or camera leaves the selection */
    Ed_SelSync();
    if (pick.layer >= ED_SEL_LAYERS || pick.index < 0 || (uint32_t)pick.index >= eds.size[pick.layer]) return;
    eds.count += !eds.on[pick.layer][pick.index], eds.on[pick.layer][pick.index] = 1;
    ed.sel = pick;
}

/* One taken out of the set; the main object passes to the first that is left. */
void Ed_SelRemove(edPick_t pick) {
    if (!Ed_Selected(pick.layer, (uint32_t)pick.index)) return;
    eds.on[pick.layer][pick.index] = 0, eds.count--;
    ed.sel.index = -1;
    FOR_LOOP(l, ED_SEL_LAYERS) FOR_LOOP(i, eds.size[l]) {
        if (!eds.on[l][i] || ed.sel.index >= 0) continue;
        ed.sel = (edPick_t){ (edLayer_t)l, (int32_t)i };
    }
}

/* Room for n drag origins. */
static bool Ed_SelRoom(uint32_t n) {
    float *from = realloc(eds.from, MAX(n, 1) * 3 * sizeof(*from));
    if (!from) return Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory to move %u objects", n), false;
    eds.from = from, ARRAY_COUNT(eds.from) = n;
    return true;
}

/* A left press on the map with no tool chosen. On an object: it is selected alone, or with Shift joins the set (and
 * leaves it when it was in it), and a drag moves the set; a double-click opens its properties. On bare ground: a
 * rectangle begins, which replaces the selection or with Shift adds to it.
 * TODO: Shift taking a selected object out, and what World Editor 1.29.2's Ctrl does, are not measured. */
void Ed_SelPress(SDL_Event const *e) {
    edPick_t const pick = Ed_Pick((float)e->button.x, (float)e->button.y);
    bool const shift = SDL_GetModState() & KMOD_SHIFT;
    uint32_t n = 0;
    if (pick.index < 0) {
        if (!shift) Ed_SelNone();
        eds.anchor = ed.pointer = nk_vec2((float)e->button.x, (float)e->button.y);
        eds.add = shift, ed.drag = DRAG_SELECT;
        return;
    }
    if (shift && Ed_Selected(pick.layer, (uint32_t)pick.index)) {
        Ed_SelRemove(pick);
        return;
    }
    if (shift) Ed_SelAdd(pick);
    else ed.sel = pick; /* one of the set: the set stays and this is its main object; another: it alone */
    if (e->button.clicks >= 2 && !shift) {
        Ed_CmdObjectProps();
        return;
    }
    if (!Ed_SelRoom(Ed_SelCount())) return;
    FOR_LOOP(l, ED_SEL_LAYERS) FOR_LOOP(i, eds.size[l])
        if (eds.on[l][i]) memcpy(&eds.from[3 * n++], Ed_Pos(l, i), 3 * sizeof(float));
    ed.drag = DRAG_MOVE;
}

/* The pointer moved over a ground point during a drag: the main object goes there and the rest of the set keeps its
 * place around it. Each stands on the ground under it while it moves, as high over it as it was picked up, which is
 * where the move will leave it (Ed_MovedZ). */
void Ed_SelDragTo(float x, float y) {
    float const *at = Ed_Pos(ed.sel.layer, ed.sel.index), dx = x - at[0], dy = y - at[1];
    uint32_t k = 0;
    FOR_LOOP(l, ED_SEL_LAYERS) FOR_LOOP(i, eds.size[l]) {
        if (!eds.on[l][i]) continue;
        float *pos = Ed_Pos(l, i);
        pos[0] += dx, pos[1] += dy, pos[2] = Ed_MovedZ(l, i, &eds.from[3 * k++], pos);
    }
}

/* The drag of the set ends: every record that moved becomes a move in the history, one edit for all of them. */
static void Ed_SelMoved(void) {
    edCmd_t *cmds = malloc(MAX(ARRAY_COUNT(eds.from), 1) * sizeof(*cmds));
    uint32_t n = 0, k = 0;
    if (!cmds) return (void)Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for the move's undo");
    FOR_LOOP(l, ED_SEL_LAYERS) FOR_LOOP(i, eds.size[l]) {
        if (!eds.on[l][i]) continue;
        float const *from = &eds.from[3 * k++];
        float *to = Ed_Pos(l, i), z = Ed_MovedZ(l, i, from, to);
        to[2] = from[2]; /* the z it was picked up with: the move works the new one out from it, as Ed_Move does */
        if (from[0] == to[0] && from[1] == to[1]) continue;
        cmds[n++] = (edCmd_t){ .kind = CMD_MOVE, .layer = l, .index = i, .from = { from[0], from[1] }, .to = { to[0], to[1] }, .z = { from[2], z } };
    }
    if (n == 1) Ed_Move(cmds[0].layer, cmds[0].index, cmds[0].from, cmds[0].to);
    else if (n) Ed_GroupRun(cmds, n, S_COUNT);
    free(cmds);
}

/* The rectangle between where the button went down and the pointer, in window pixels. */
static struct nk_rect Ed_SelRect(void) {
    struct nk_vec2 const a = eds.anchor, b = ed.pointer;
    return nk_rect(MIN(a.x, b.x), MIN(a.y, b.y), fabsf(a.x - b.x), fabsf(a.y - b.y));
}

/* The rectangle let go: the doodads and units of the shown layers whose position it holds join the set. One no
 * larger than ED_SEL_SLOP was a click on bare ground and selects nothing. */
static void Ed_SelSweep(void) {
    struct nk_rect const r = Ed_SelRect();
    if (r.w <= ED_SEL_SLOP && r.h <= ED_SEL_SLOP) return;
    FOR_LOOP(l, ED_SEL_LAYERS) FOR_LOOP(i, ed.layers[l] ? Ed_SelRecords(l) : 0) {
        float const *pos = Ed_Pos(l, i);
        struct nk_vec2 p;
        if (!Ed_Project(pos[0], pos[1], pos[2], &p) || p.x < r.x || p.y < r.y || p.x > r.x + r.w || p.y > r.y + r.h) continue;
        Ed_SelAdd((edPick_t){ (edLayer_t)l, (int32_t)i });
    }
    Ed_ClipTerrSweep(r); /* after the objects: the first one added empties the selection */
}

/* A drag ended (ed_view.c's Ed_EndDrag). */
void Ed_SelRelease(edDrag_t drag) {
    if (drag == DRAG_MOVE) Ed_SelMoved();
    else if (drag == DRAG_SELECT) Ed_SelSweep();
}

/* Select All takes the layer the palette window shows, doodads or units, and under any other palette both.
 * TODO: World Editor 1.29.2's Select All is not measured (under its Region and Camera palettes it would take those);
 * WESTRING_MENU_SELECTALL_SPECIAL is not built. */
bool Ed_CanSelectAll(void) { return ed.doc.open && !Ed_ScriptShown(); }

void Ed_CmdSelectAll(void) {
    Ed_EndDrag();
    Ed_SelNone();
    FOR_LOOP(l, ED_SEL_LAYERS) {
        bool const other = edd.palette == (l == LAYER_DOODADS ? PALETTE_UNITS : PALETTE_DOODADS);
        FOR_LOOP(i, other || !ed.layers[l] ? 0 : Ed_SelRecords(l)) Ed_SelAdd((edPick_t){ (edLayer_t)l, (int32_t)i });
    }
}

/* Delete: the selected region, camera or single object as before, a set of several as one edit, each layer's records
 * from the last down so no delete moves one that is still to go. */
void Ed_SelDelete(void) {
    uint32_t const count = Ed_SelCount();
    uint32_t n = 0;
    if (count < 2) return Ed_Delete(ed.sel.layer, (uint32_t)ed.sel.index);
    edCmd_t *cmds = malloc(count * sizeof(*cmds));
    if (!cmds) return (void)Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory to delete %u objects", count);
    FOR_LOOP(l, ED_SEL_LAYERS) for (uint32_t i = eds.size[l]; i-- > 0;)
        if (eds.on[l][i]) cmds[n++] = (edCmd_t){ .kind = CMD_DELETE, .layer = l, .index = i };
    Ed_GroupRun(cmds, n, S_COUNT);
    free(cmds);
}

/* The box of a placement drawn as its model: a square as wide as its selection circle on the screen (at least
 * ED_SEL_MIN each way), standing on the point the object stands on. False without a model or behind the camera.
 * TODO: World Editor 1.29.2's own mark of a selected doodad is its code's and not measured; the renderer hands the
 * editor no model bounds, so the box takes the selection circle's size, not the model's. */
static bool Ed_SelBox(edLayer_t layer, uint32_t index, struct nk_rect *box) {
    static float const axes[3][3] = { { 1, 0, 0 }, { 0, 1, 0 }, { 0, 0, 1 } };
    edModel_t const *m = Ed_RecordModel(layer, index);
    float const *pos = Ed_Pos(layer, index);
    struct nk_vec2 base, top, p;
    float half = ED_SEL_MIN;
    if (!m || !m->model || !Ed_Project(pos[0], pos[1], pos[2], &base)) return false;
    /* the radius as the screen shows it: the longest of its three axes' projections, whatever the view's angles */
    FOR_LOOP(i, 3) {
        if (!Ed_Project(pos[0] + axes[i][0] * m->radius, pos[1] + axes[i][1] * m->radius, pos[2] + axes[i][2] * m->radius, &p)) continue;
        half = MAX(half, sqrtf((p.x - base.x) * (p.x - base.x) + (p.y - base.y) * (p.y - base.y)));
    }
    if (!Ed_Project(pos[0], pos[1], pos[2] + m->radius, &top)) top = base;
    *box = nk_rect(base.x - half, MIN(top.y, base.y) - half, 2 * half, 2 * half);
    return true;
}

/* Every selected doodad's and unit's box that is on the window, ED_SEL_BOXES at most, and the rectangle a drag from
 * bare ground is drawing. */
void Ed_DrawSelection(struct nk_command_buffer *out) {
    uint32_t left = ED_SEL_BOXES, over = 0;
    FOR_LOOP(l, ED_SEL_LAYERS) FOR_LOOP(i, ed.layers[l] && Ed_SelCount() ? eds.size[l] : 0) {
        struct nk_rect box;
        if (!eds.on[l][i] || !Ed_SelBox(l, i, &box)) continue;
        if (box.x > ed.window.width || box.y > ed.window.height || box.x + box.w < 0 || box.y + box.h < 0) continue;
        if (!left) over++;
        else left--, nk_stroke_rect(out, box, 0, ED_SEL_LINE, ed_sel_color);
    }
    if (over && !eds.crowded) fprintf(stderr, "editor: %u more selected objects in view than the %u boxes a frame draws\n", over, ED_SEL_BOXES);
    eds.crowded = over != 0;
    Ed_DrawTerrSelection(out);
    if (ed.drag == DRAG_SELECT) nk_stroke_rect(out, Ed_SelRect(), 0, 1, ed_sel_color);
}
