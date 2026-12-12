/*
 * ed_outliner.c - searchable Scene Outliner panel with layer filter chips and virtualized list (ed_outliner.h).
 */
#include "ed_outliner.h"
#include "ed_doodad.h"
#include "ed_unit.h"
#include "ed_viewsel.h"
#include <stdio.h>
#include <string.h>

#define ED_OUT_ROW_H 22.0f // pixels; height of one entity row in the Scene Outliner
#define ED_OUT_TAG_W 36.0f // pixels; the layer badge's column, wide enough for a unit's "U16" with the badge's insets

typedef struct {
    edLayer_t layer;
    uint32_t index;
    char tag[8];
    char label[96];
} edOutRow_t;

static struct {
    char query[ED_OUTLINER_QUERY];
    int32_t filter; /* -1: all, else edLayer_t */
    edOutRow_t rows[ED_OUTLINER_MAX];
    uint32_t count;
} edo;

void Ed_OutlinerInit(void) { memset(&edo, 0, sizeof(edo)), edo.filter = -1; }
void Ed_OutlinerSetQuery(cstring_t query) { snprintf(edo.query, sizeof(edo.query), "%s", query ? query : ""); }
void Ed_OutlinerSetFilter(int32_t layer_filter) { edo.filter = layer_filter; }
uint32_t Ed_OutlinerCount(void) { return edo.count; }

static void Ed_OutFormat(edLayer_t layer, uint32_t index, char tag[8], char out[96]) {
    if (layer == LAYER_UNITS) {
        dooUnit_t const *u = &((unitsFile_t const *)ed.doc.place[LAYER_UNITS])->units[index];
        if (u->id == MAKEFOURCC('s', 'l', 'o', 'c')) {
            snprintf(tag, 8, "S%u", u->player + 1);
            snprintf(out, 96, "Player %u Start", u->player + 1);
            return;
        }
        cstring_t name = NULL;
        FOR_EACH_ARRAY(edUnitObj_t, obj, edu.objects)
            if (obj->b.value == u->id && obj->b.text[0]) { name = obj->b.text; break; }
        snprintf(tag, 8, "U%u", u->player + 1);
        if (name) snprintf(out, 96, "%.80s (%.4s)", name, (char const *)&u->id);
        else snprintf(out, 96, "%.4s #%u", (char const *)&u->id, index);
    } else if (layer == LAYER_DOODADS) {
        dooDoodad_t const *d = &((dooFile_t const *)ed.doc.place[LAYER_DOODADS])->doodads[index];
        cstring_t name = NULL;
        FOR_EACH_ARRAY(edObject_t, obj, edd.objects)
            if (obj->row->id == d->id && obj->name[0]) { name = obj->name; break; }
        snprintf(tag, 8, "D");
        if (name) snprintf(out, 96, "%.80s (%.4s)", name, (char const *)&d->id);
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

/* The theme colour each layer's badge is tinted with: units the accent, doodads green, regions amber, cameras a
 * violet between the accent and red, so a mixed list sorts itself by colour. */
static struct nk_color Ed_OutLayerColor(edLayer_t layer) {
    edpTheme_t const *t = Edp_Theme();
    if (layer == LAYER_UNITS) return t->accent;
    if (layer == LAYER_DOODADS) return t->success;
    if (layer == LAYER_REGIONS) return t->warning;
    return Edp_ColorMix(t->accent, t->danger, 0.5f);
}

static void Ed_OutRebuild(void) {
    static edLayer_t const order[4] = { LAYER_UNITS, LAYER_REGIONS, LAYER_CAMERAS, LAYER_DOODADS };
    edo.count = 0;
    if (!ed.doc.open) return;
    FOR_LOOP(k, 4) {
        edLayer_t const layer = order[k];
        if (edo.filter >= 0 ? edo.filter != (int32_t)layer : !ed.layers[layer]) continue;
        edList_t const *list = Ed_List(layer);
        if (!list) continue;
        uint32_t const n = ARRAY_COUNT(list->recs);
        FOR_LOOP(i, n) {
            if (edo.count >= ED_OUTLINER_MAX) return;
            char tag[8], label[96];
            Ed_OutFormat(layer, i, tag, label);
            if (edo.query[0] && Edp_FuzzyScore(edo.query, label) < 0) continue;
            edOutRow_t *row = &edo.rows[edo.count++];
            row->layer = layer, row->index = i;
            snprintf(row->tag, sizeof(row->tag), "%s", tag);
            snprintf(row->label, sizeof(row->label), "%s", label);
        }
    }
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
        snprintf(hdr, sizeof(hdr), "%u items", edo.count);
        nk_layout_row_dynamic(nk, 18.0f, 1);
        nk_label_colored(nk, hdr, NK_TEXT_LEFT, t->text_muted);
        float const list_h = MAX(48.0f, bounds.h - 90.0f);
        nk_layout_row_dynamic(nk, list_h, 1);
        if (nk_group_begin(nk, "ed_out_list", 0)) {
            struct nk_window const *g = nk->current;
            float const sy = g ? (float)g->scrollbar.y : 0.0f;
            float const row_w = nk_window_get_content_region(nk).w;
            struct nk_color const zebra = Edp_ColorMix(t->surface, t->surface_alt, 0.5f);
            edpListClip_t const clip = Edp_ListClipCompute(edo.count, ED_OUT_ROW_H + nk->style.window.spacing.y, sy, list_h);
            if (clip.first > 0) {
                nk_layout_row_dynamic(nk, clip.first * (ED_OUT_ROW_H + nk->style.window.spacing.y), 1);
                nk_spacing(nk, 1);
            }
            for (uint32_t i = clip.first; i < clip.last; i++) {
                edOutRow_t const *row = &edo.rows[i];
                bool const sel = ed.sel.index == (int32_t)row->index && ed.sel.layer == row->layer;
                nk_layout_row(nk, NK_STATIC, ED_OUT_ROW_H, 2, (float[]){ ED_OUT_TAG_W, MAX(80.0f, row_w - ED_OUT_TAG_W - 6.0f) });
                struct nk_rect const tb = nk_widget_bounds(nk);
                /* zebra rows and a tinted badge for the layer, as a hierarchy's rows read at a glance */
                if (i & 1) nk_fill_rect(nk_window_get_canvas(nk), nk_rect(tb.x, tb.y, row_w, tb.h), 0.0f, zebra);
                struct nk_color const lc = Ed_OutLayerColor(row->layer);
                Edp_Badge(nk, row->tag, Edp_ColorAlpha(lc, sel ? 110 : 44), sel ? t->text : lc);
                struct nk_rect const rb = nk_widget_bounds(nk);
                bool const dbl = nk_input_is_mouse_click_in_rect(&nk->input, NK_BUTTON_DOUBLE, rb);
                nk_bool chosen = sel;
                if (nk_selectable_label(nk, row->label, NK_TEXT_LEFT, &chosen)) {
                    ed.sel = (edPick_t){ row->layer, (int32_t)row->index };
                    ed.brush.tool = -1, edd.object = edu.object = -1;
                }
                if (dbl) {
                    ed.sel = (edPick_t){ row->layer, (int32_t)row->index };
                    Ed_CmdViewSelection();
                }
            }
            if (clip.last < edo.count) {
                nk_layout_row_dynamic(nk, (edo.count - clip.last) * (ED_OUT_ROW_H + nk->style.window.spacing.y), 1);
                nk_spacing(nk, 1);
            }
            nk_group_end(nk);
        }
    }
    nk_end(nk);
}
