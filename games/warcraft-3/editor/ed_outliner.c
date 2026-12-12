/*
 * ed_outliner.c - searchable Scene Outliner panel with layer filter chips and virtualized list (ed_outliner.h,
 * docs/editor/outliner.md). Every record of the shown layers has a row, however many: the list once stopped at 2048
 * without a word, and (2)EchoIsles' 2588 records lost their scattered doodads. A row holds its record's layer and
 * index; its text is written for the rows on screen, or for every record while the search filters. A unit's badge
 * reads as its owner, as World Editor names the player (ed_names.c), on the player's colour. A click selects the row
 * and brings the Inspector forward; Ctrl adds a row to the set or takes it out, Shift selects the rows from the last
 * one clicked, as ed_select.c's set of doodads and units holds them and the viewport shows them.
 */
#include "ed_outliner.h"
#include "ed_doodad.h"
#include "ed_names.h"
#include "ed_select.h"
#include "ed_unit.h"
#include "ed_viewsel.h"
#include "ed_workspace.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ED_OUT_ROW_H 22.0f // pixels; height of one entity row in the Scene Outliner
#define ED_OUT_TAG_W 36.0f // pixels; the badge's column, wide enough for an owner's "P24" with the badge's insets
#define ED_OUT_STRIPE 3.0f // pixels; the solid left edge of a unit's badge in its owner's colour

static struct {
    char query[ED_OUTLINER_QUERY];
    int32_t filter;        /* -1: all, else edLayer_t */
    ARRAY(edPick_t, rows); /* the rows, the matched records' layers and indices in the list's order */
    uint32_t room;         /* rows allocated */
    uint32_t total;        /* records of the shown layers, matched or not */
    int32_t anchor;        /* the row Shift selects from, the last one clicked; -1: none */
} edo;

void Ed_OutlinerInit(void) { free(edo.rows), memset(&edo, 0, sizeof(edo)), edo.filter = edo.anchor = -1; }
void Ed_OutlinerSetQuery(cstring_t query) { snprintf(edo.query, sizeof(edo.query), "%s", query ? query : ""); }
void Ed_OutlinerSetFilter(int32_t layer_filter) { edo.filter = layer_filter; }
uint32_t Ed_OutlinerCount(void) { return ARRAY_COUNT(edo.rows); }

bool Ed_OutlinerRow(uint32_t i, edPick_t *pick) {
    if (i >= ARRAY_COUNT(edo.rows)) return false;
    *pick = edo.rows[i];
    return true;
}

/* A row's badge and text: a unit's owner badge (ed_names.c) and its type's palette name, a doodad's palette name, a
 * region's or a camera's own name. The Command Palette's search reads the same (ed_search.c). */
void Ed_OutFormat(edLayer_t layer, uint32_t index, char tag[8], char out[96]) {
    if (layer == LAYER_UNITS) {
        dooUnit_t const *u = &((unitsFile_t const *)ed.doc.place[LAYER_UNITS])->units[index];
        edUnitObj_t const *obj = Ed_UnitObjOf(u->id);
        Ed_OwnerTag(u->player, tag);
        if (obj && obj->b.text[0]) snprintf(out, 96, "%.80s (%.4s)", obj->b.text, (char const *)&u->id);
        else snprintf(out, 96, "%.4s #%u", (char const *)&u->id, index);
    } else if (layer == LAYER_DOODADS) {
        dooDoodad_t const *d = &((dooFile_t const *)ed.doc.place[LAYER_DOODADS])->doodads[index];
        edObject_t const *obj = Ed_DoodadObjOf(d->id);
        snprintf(tag, 8, "D");
        if (obj && obj->name[0]) snprintf(out, 96, "%.80s (%.4s)", obj->name, (char const *)&d->id);
        else snprintf(out, 96, "%.4s #%u", (char const *)&d->id, index);
    } else if (layer == LAYER_REGIONS) {
        w3rRegion_t const *r = &((w3rFile_t const *)ed.doc.place[LAYER_REGIONS])->regions[index];
        snprintf(tag, 8, "R");
        snprintf(out, 96, "%s", r->name && r->name[0] ? r->name : "Region");
    } else {
        w3cCamera_t const *c = &((w3cFile_t const *)ed.doc.place[LAYER_CAMERAS])->cameras[index];
        snprintf(tag, 8, "C");
        snprintf(out, 96, "%s", c->name && c->name[0] ? c->name : "Camera");
    }
}

/* The colour a row's badge is tinted with: a unit its owner's (ed_names.c), doodads green, regions amber, cameras a
 * violet between the accent and red, so a mixed list sorts itself by colour. */
static struct nk_color Ed_OutRowColor(edPick_t row) {
    edpTheme_t const *t = Edp_Theme();
    unitsFile_t const *units = ed.doc.place[LAYER_UNITS];
    if (row.layer == LAYER_UNITS) return Ed_OwnerColor(units->units[row.index].player);
    if (row.layer == LAYER_DOODADS) return t->success;
    if (row.layer == LAYER_REGIONS) return t->warning;
    return Edp_ColorMix(t->accent, t->danger, 0.5f);
}

/* Room for n rows; false, logged, when memory runs out, and the list shows none until it has room. */
static bool Ed_OutRoom(uint32_t n) {
    edPick_t *rows = n > edo.room ? realloc(edo.rows, n * sizeof(*rows)) : edo.rows;
    if (n > edo.room && !rows) return fprintf(stderr, "editor: out of memory for the Outliner's %u rows\n", n), false;
    edo.rows = rows, edo.room = MAX(edo.room, n);
    return true;
}

/* The rows of the shown layers, units first and doodads, the most numerous, last; with a search only the records
 * whose text matches it. */
static void Ed_OutRebuild(void) {
    static edLayer_t const order[4] = { LAYER_UNITS, LAYER_REGIONS, LAYER_CAMERAS, LAYER_DOODADS };
    edList_t const *lists[4] = { NULL };
    uint32_t n = 0;
    edo.total = 0, ARRAY_COUNT(edo.rows) = 0;
    FOR_LOOP(k, ed.doc.open ? 4 : 0) {
        bool const shown = edo.filter >= 0 ? edo.filter == (int32_t)order[k] : ed.layers[order[k]];
        lists[k] = shown ? Ed_List(order[k]) : NULL;
        edo.total += lists[k] ? ARRAY_COUNT(lists[k]->recs) : 0;
    }
    if (!Ed_OutRoom(edo.total)) return;
    FOR_LOOP(k, 4) FOR_LOOP(i, lists[k] ? ARRAY_COUNT(lists[k]->recs) : 0) {
        char tag[8], label[96];
        if (edo.query[0] && (Ed_OutFormat(order[k], i, tag, label), Edp_FuzzyScore(edo.query, label) < 0)) continue;
        edo.rows[n++] = (edPick_t){ order[k], (int32_t)i };
    }
    ARRAY_COUNT(edo.rows) = n;
}

/* A click on row i. Alone it selects the row's record; with Ctrl a doodad or unit joins the set or leaves it; with
 * Shift the rows from the last one clicked to this one become the set, or join it with Ctrl as well. A region or a
 * camera is selected alone, as the set holds neither. The Inspector comes forward on what was clicked. */
static void Ed_OutClick(int32_t i) {
    edPick_t const pick = edo.rows[i];
    SDL_Keymod const mod = SDL_GetModState();
    bool const ctrl = mod & KMOD_CTRL, shift = mod & KMOD_SHIFT, set = pick.layer < ED_SEL_LAYERS;
    ed.brush.tool = -1, edd.object = edu.object = -1;
    if (set && shift && edo.anchor >= 0 && edo.anchor < (int32_t)ARRAY_COUNT(edo.rows)) {
        if (!ctrl) Ed_SelNone();
        for (int32_t k = MIN(edo.anchor, i); k <= MAX(edo.anchor, i); k++)
            if (edo.rows[k].layer < ED_SEL_LAYERS) Ed_SelAdd(edo.rows[k]);
        Ed_SelAdd(pick); /* the clicked row is the main object, the one the Inspector shows */
    } else if (set && ctrl && Ed_Selected(pick.layer, (uint32_t)pick.index)) {
        Ed_SelRemove(pick), edo.anchor = i;
    } else if (set && ctrl) {
        Ed_SelAdd(pick), edo.anchor = i;
    } else {
        Ed_SelNone(), ed.sel = pick, edo.anchor = i;
    }
    Ed_WorkspaceShowInspector();
}

/* One row: zebra stripe, the badge (a unit's on its owner's colour with the owner's name as its tooltip) and the
 * selectable text; a double-click also focuses the view on it. */
static void Ed_OutRow(struct nk_context *nk, uint32_t i, float row_w) {
    edpTheme_t const *t = Edp_Theme();
    edPick_t const row = edo.rows[i];
    char tag[8], label[96], owner[ED_MAX_STRING];
    bool const sel = Ed_Selected(row.layer, (uint32_t)row.index), unit = row.layer == LAYER_UNITS;
    Ed_OutFormat(row.layer, (uint32_t)row.index, tag, label);
    nk_layout_row(nk, NK_STATIC, ED_OUT_ROW_H, 2, (float[]){ ED_OUT_TAG_W, MAX(80.0f, row_w - ED_OUT_TAG_W - 6.0f) });
    struct nk_rect const tb = nk_widget_bounds(nk);
    struct nk_command_buffer *cv = nk_window_get_canvas(nk);
    if (i & 1) nk_fill_rect(cv, nk_rect(tb.x, tb.y, row_w, tb.h), 0.0f, Edp_ColorMix(t->surface, t->surface_alt, 0.5f));
    struct nk_color const lc = Ed_OutRowColor(row);
    Edp_Badge(nk, tag, Edp_ColorAlpha(lc, unit ? (sel ? 150 : 80) : (sel ? 110 : 44)), sel || unit ? t->text : lc);
    if (unit) nk_fill_rect(cv, nk_rect(tb.x, tb.y, ED_OUT_STRIPE, tb.h), EDP_RADIUS_SM * 0.5f, lc);
    if (unit && nk_input_is_mouse_hovering_rect(&nk->input, tb))
        nk_tooltip(nk, Ed_OwnerName(((unitsFile_t const *)ed.doc.place[LAYER_UNITS])->units[row.index].player, owner));
    struct nk_rect const rb = nk_widget_bounds(nk);
    bool const dbl = nk_input_is_mouse_click_in_rect(&nk->input, NK_BUTTON_DOUBLE, rb);
    nk_bool chosen = sel;
    if (nk_selectable_label(nk, label, NK_TEXT_LEFT, &chosen)) Ed_OutClick((int32_t)i);
    if (dbl) Ed_SelNone(), ed.sel = row, Ed_CmdViewSelection();
}

void Ed_OutlinerPanelDraw(edpPanel_t *panel, struct nk_context *nk, struct nk_rect bounds) {
    (void)panel;
    edpTheme_t const *t = Edp_Theme();
    Ed_OutRebuild();
    nk_flags const fl = NK_WINDOW_NO_SCROLLBAR | Ed_BarFlags(); /* flush in its dock, as every docked panel */
    if (nk_begin(nk, "ed_outliner", bounds, fl)) {
        Edp_SearchBox(nk, edo.query, sizeof(edo.query), "Filter scene...");
        static struct { cstring_t name; int32_t f; } const tabs[5] = {
            { "All", -1 }, { "Unit", LAYER_UNITS }, { "Dood", LAYER_DOODADS },
            { "Reg", LAYER_REGIONS }, { "Cam", LAYER_CAMERAS },
        };
        nk_layout_row_dynamic(nk, 22.0f, 5);
        FOR_LOOP(i, 5) if (Edp_ButtonPill(nk, tabs[i].name, edo.filter == tabs[i].f)) edo.filter = tabs[i].f;
        char hdr[64];
        uint32_t const count = ARRAY_COUNT(edo.rows);
        if (edo.query[0]) snprintf(hdr, sizeof(hdr), "%u of %u", count, edo.total);
        else snprintf(hdr, sizeof(hdr), "%u items", count);
        nk_layout_row_dynamic(nk, 18.0f, 1);
        nk_label_colored(nk, hdr, NK_TEXT_LEFT, t->text_muted);
        float const list_h = MAX(48.0f, bounds.h - 90.0f), pitch = ED_OUT_ROW_H + nk->style.window.spacing.y;
        nk_layout_row_dynamic(nk, list_h, 1);
        if (nk_group_begin(nk, "ed_out_list", 0)) {
            struct nk_window const *g = nk->current;
            float const sy = g ? (float)g->scrollbar.y : 0.0f, row_w = nk_window_get_content_region(nk).w;
            edpListClip_t const clip = Edp_ListClipCompute(count, pitch, sy, list_h);
            if (clip.first > 0) nk_layout_row_dynamic(nk, clip.first * pitch, 1), nk_spacing(nk, 1);
            for (uint32_t i = clip.first; i < clip.last; i++) Ed_OutRow(nk, i, row_w);
            if (clip.last < count) nk_layout_row_dynamic(nk, (count - clip.last) * pitch, 1), nk_spacing(nk, 1);
            nk_group_end(nk);
        }
    }
    nk_end(nk);
}
