/*
 * test_editor_small_window.c - the editor in a 1280x720 window at a UI scale of 150% and 200% (853x480 and 640x360
 * editor pixels, docs/editor/fit.md#small-windows, #1343). Every part of the top bar, the toolbar and the status bar
 * lies inside the window and over no other part, a text drawn into a cell no wider than the cell (a cut text ends in
 * "..."); the Outliner ends above the Minimap and shows whole rows, at least ED_OUT_MIN_ROWS of them; the Inspector
 * scrolls, so its last row (Focus) can be brought up whole above the status bar. On the pathing map with its footman
 * selected and the pointer on the map, so the status bar's line holds the point, the cliff level and the selection.
 */
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_object.h"
#include "games/warcraft-3/editor/ed_object_filter.h"
#include "games/warcraft-3/editor/ed_outliner.h"
#include "games/warcraft-3/editor/ed_select.h"
#include "games/warcraft-3/editor/ed_status.h"
#include "games/warcraft-3/editor/ed_workspace.h"

#define TSW_FOOTMAN 1       // hfoo's index in the pathing map's war3mapUnits.doo
#define TSW_SLOP 1.0f       // pixels; Nuklear lays out in floats and draws in shorts
#define TSW_FAR 100000      // pixels; a scroll past any panel's end: Nuklear holds it at the end
#define TSW_LABEL_X 40.0f   // pixels; past the Outliner's badge column (ed_outliner.c's ED_OUT_TAG_W, 36): a row's name
#define TSW_COUNT " items"  // the end of the Outliner's count above its list: "15 items"

/* A scale and the bars' parts that still show at it; what does not fit folds away in this order, each part still a
 * command of the Command Palette: the search field down to its magnifier and key chip, the theme toggle, the workspace
 * pills; in the toolbar the dock toggles, which go together. */
static struct {
    cstring_t scale;
    cstring_t shown[4];
} const tsw_scales[] = {
    { "1.5", { "Ctrl+K", "Light", "Terrain", "Console" } },
    { "2", { "Ctrl+K" } },
};
static uint32_t tsw_at; /* the case of the running run */

/* Whether a and b share some of the band from y to y + h. */
static bool TSW_SameBand(struct nk_rect a, struct nk_rect b) { return a.y < b.y + b.h && b.y < a.y + a.h; }

/* Whether r lies inside the band from top to bottom. */
static bool TSW_In(struct nk_rect r, float top, float bottom) { return r.y >= top - TSW_SLOP && r.y < bottom; }

/* The parts of one bar, from top to bottom: each inside the window, no wider than its cell, over no other. */
static void TSW_Bar(cstring_t name, float top, float bottom) {
    FOR_LOOP(i, te.num_texts) {
        teText_t const *a = &te.texts[i];
        float const aw = Ed_TextWidth(a->text);
        if (!a->text[0] || !TSW_In(a->rect, top, bottom)) continue;
        if (a->rect.x < -TSW_SLOP || a->rect.x + aw > (float)ed.window.width + TSW_SLOP)
            fprintf(stderr, "%s: \"%s\" at %.0f, %.0f wide, past the window's %u\n", name, a->text, a->rect.x, aw, ed.window.width);
        T_ASSERT(a->rect.x >= -TSW_SLOP && a->rect.x + aw <= (float)ed.window.width + TSW_SLOP);
        if (aw > a->rect.w + TSW_SLOP) fprintf(stderr, "%s: \"%s\" is %.0f wide in a cell of %.0f\n", name, a->text, aw, a->rect.w);
        T_ASSERT(aw <= a->rect.w + TSW_SLOP);
        for (uint32_t j = i + 1; j < te.num_texts; j++) {
            teText_t const *b = &te.texts[j];
            float const bw = Ed_TextWidth(b->text);
            if (!b->text[0] || !TSW_In(b->rect, top, bottom) || !TSW_SameBand(a->rect, b->rect)) continue;
            bool const apart = a->rect.x + aw <= b->rect.x + TSW_SLOP || b->rect.x + bw <= a->rect.x + TSW_SLOP;
            if (!apart) fprintf(stderr, "%s: \"%s\" lies over \"%s\"\n", name, a->text, b->text);
            T_ASSERT(apart);
        }
    }
}

/* Every cell of the top bar inside the window: a part past its right edge is cut, not folded. */
static void TSW_Cells(float bottom) {
    FOR_LOOP(i, te.num_texts) {
        struct nk_rect const r = te.texts[i].rect;
        if (r.y >= bottom) continue;
        if (r.x + r.w > (float)ed.window.width + TSW_SLOP) fprintf(stderr, "top bar: \"%s\"'s cell ends at %.0f\n", te.texts[i].text, r.x + r.w);
        T_ASSERT(r.x + r.w <= (float)ed.window.width + TSW_SLOP);
    }
}

/* The status bar's line about the pointer and the selection: whole, or cut with "..." at its end. */
static void TSW_StatusLine(void) {
    char info[6 * ED_MAX_STRING];
    teText_t const *t = NULL;
    Ed_StatusInfo(info, sizeof(info));
    T_ASSERT(info[0] != '\0');
    FOR_LOOP(i, te.num_texts) if (!strncmp(te.texts[i].text, info, 4)) t = &te.texts[i];
    T_NOT_NULL(t);
    if (!t) return;
    size_t const n = strlen(t->text);
    bool const ok = !strcmp(t->text, info) || (n > 3 && !strcmp(t->text + n - 3, "..."));
    if (!ok) fprintf(stderr, "status: \"%s\" is \"%s\" cut without \"...\"\n", t->text, info);
    T_ASSERT(ok);
}

/* The Outliner ends where the Minimap starts and every text in it is whole, ED_OUT_MIN_ROWS rows at least. */
static void TSW_Outliner(void) {
    struct nk_window const *o = nk_window_find(ed.nk, "ed_outliner"), *m = nk_window_find(ed.nk, "minimap");
    uint32_t rows = 0;
    T_NOT_NULL(o);
    if (!o) return;
    float bottom = o->bounds.y + o->bounds.h;
    if (m && !(m->flags & NK_WINDOW_HIDDEN)) {
        if (bottom > m->bounds.y + TSW_SLOP) fprintf(stderr, "outliner: ends at %.0f, the minimap starts at %.0f\n", bottom, m->bounds.y);
        T_ASSERT(bottom <= m->bounds.y + TSW_SLOP);
        bottom = MIN(bottom, m->bounds.y);
    }
    FOR_LOOP(i, te.num_texts) {
        teText_t const *t = &te.texts[i];
        if (t->rect.x < o->bounds.x || t->rect.x >= o->bounds.x + o->bounds.w || t->rect.y < o->bounds.y || t->rect.y >= bottom) continue;
        if (t->rect.y + t->rect.h > bottom + TSW_SLOP) fprintf(stderr, "outliner: \"%s\" is cut at %.0f\n", t->text, bottom);
        T_ASSERT(t->rect.y + t->rect.h <= bottom + TSW_SLOP);
    }
    /* the rows: the names right of the badges, below the count */
    teText_t const *count = NULL;
    FOR_LOOP(i, te.num_texts) if (strstr(te.texts[i].text, TSW_COUNT) && te.texts[i].rect.x < o->bounds.x + o->bounds.w) count = &te.texts[i];
    T_NOT_NULL(count);
    FOR_LOOP(i, te.num_texts) {
        teText_t const *t = &te.texts[i];
        rows += count && t->rect.x > o->bounds.x + TSW_LABEL_X && t->rect.x < o->bounds.x + o->bounds.w &&
                t->rect.y >= count->rect.y + count->rect.h && t->rect.y + t->rect.h <= bottom + TSW_SLOP;
    }
    if (rows < ED_OUT_MIN_ROWS) fprintf(stderr, "outliner: %u whole rows\n", rows);
    T_ASSERT(rows >= ED_OUT_MIN_ROWS);
}

static void TSW_Step(void) {
    edpDock_t const *dock = Ed_WorkspaceDock();
    struct nk_window *ins;
    teText_t const *t;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        Ed_SelNone(), ed.sel = (edPick_t){ LAYER_UNITS, TSW_FOOTMAN };
        Edp_PanelActivate(Ed_WorkspaceDock(), "wc3.inspector");
        TE_Move(ed.scale * (dock->rects.center.x + dock->rects.center.w / 2), ed.scale * (dock->rects.center.y + dock->rects.center.h / 2));
        te.wait = 2, te.stage++;
        break;
    case 1:
        FOR_LOOP(i, 4) {
            cstring_t const part = tsw_scales[tsw_at].shown[i];
            if (part && !TE_Find(part)) fprintf(stderr, "%s does not show\n", part);
            T_ASSERT(!part || TE_Find(part));
        }
        TSW_Cells(dock->rects.menu.y + dock->rects.menu.h);
        TSW_Bar("top bar", dock->rects.menu.y, dock->rects.menu.y + dock->rects.menu.h);
        TSW_Bar("toolbar", dock->rects.toolbar.y, dock->rects.toolbar.y + dock->rects.toolbar.h);
        TSW_Bar("status bar", dock->rects.status.y, dock->rects.status.y + dock->rects.status.h);
        TSW_StatusLine();
        TSW_Outliner();
        if ((ins = nk_window_find(ed.nk, "ed_inspector"))) ins->scrollbar.y = TSW_FAR;
        te.wait = 2, te.stage++;
        break;
    case 2:
        /* the Inspector scrolled to its end: Focus, its last row, whole above the status bar */
        ins = nk_window_find(ed.nk, "ed_inspector");
        T_NOT_NULL(ins);
        T_NOT_NULL(t = TE_Find("Focus"));
        if (ins && t) {
            float const bottom = MIN(ins->bounds.y + ins->bounds.h, dock->rects.status.y);
            if (t->rect.y + t->rect.h > bottom + TSW_SLOP) fprintf(stderr, "inspector: Focus ends at %.0f, below %.0f\n", t->rect.y + t->rect.h, bottom);
            T_ASSERT(t->rect.y >= ins->bounds.y && t->rect.y + t->rect.h <= bottom + TSW_SLOP);
        }
        TE_Close(), te.stage++;
        break;
    }
}

/* The Object Editor (F6) on the fixture's upgrade RXhw (test_editor_object_names.c; chosen by Ed_ObjSelect, as the
 * tree's labels are cut at 200% too), then its Requirements by the filter: the third level's value, "Kaserne-R
 * (Ost-R), Ritter-R", is wider than its column at 200% and is drawn cut with "..." inside its cell, not cut mid-letter
 * by the column's edge. */
#define TSW_RXHW MAKEFOURCC('R', 'X', 'h', 'w') /* the fixture's upgrade of three levels */

static void TSW_StepValue(void) {
    teText_t const *t;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        Ed_ObjTab(W3O_UPGRADES), Ed_ObjOpen();
        FOR_LOOP(i, ARRAY_COUNT(edoe.objs)) if (edoe.objs[i].id == TSW_RXHW) Ed_ObjSelect((int32_t)i);
        T_ASSERT(edoe.sel >= 0 && edoe.objs[edoe.sel].id == TSW_RXHW);
        Ed_ObjFilterFocus(), te.stage++;
        break;
    case 1: if (Ed_ObjFilterTyping()) TE_Type("greq"), te.stage++; break;
    case 2:
        /* the label, cut in its own column at 200%: the row's text that starts "Stufe 3", then its value */
        t = NULL;
        FOR_LOOP(i, te.num_texts) if (!strncmp(te.texts[i].text, "Stufe 3-R", 9) && i + 1 < te.num_texts) t = &te.texts[i + 1];
        if (!t) break;
        T_ASSERT(Ed_TextWidth(t->text) <= t->rect.w + TSW_SLOP);
        T_ASSERT(strlen(t->text) > 3 && !strcmp(t->text + strlen(t->text) - 3, "..."));
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, a_small_window_cuts_object_values_with_an_ellipsis) {
    TE_Begin(TSW_StepValue);
    Cvar_Set("ed_scale", "2");
    TE_Run(TE_PATHING);
    Cvar_Set("ed_scale", "0");
    T_EQ(te.stage, 3u);
}

TEST(editor, a_small_window_fits_its_bars_lists_and_panels) {
    FOR_LOOP(s, sizeof(tsw_scales) / sizeof(*tsw_scales)) {
        fprintf(stderr, "ed_scale %s\n", tsw_scales[s].scale);
        TE_Begin(TSW_Step);
        Cvar_Set("ed_scale", tsw_scales[s].scale), tsw_at = s;
        TE_Run(TE_PATHING);
        T_EQ(te.stage, 3u);
    }
    Cvar_Set("ed_scale", "0");
}
