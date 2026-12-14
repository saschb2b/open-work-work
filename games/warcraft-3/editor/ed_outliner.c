/*
 * ed_outliner.c - searchable Scene Outliner panel with layer filter chips and virtualized list (ed_outliner.h,
 * docs/editor/outliner.md). Every record of the shown layers has a row, however many: the list once stopped at 2048
 * without a word, and (2)EchoIsles' 2588 records lost their scattered doodads. A row holds its record's layer and
 * index; its text is written for the rows on screen, or for every record while the search filters. A unit's badge
 * reads as its owner, as World Editor names the player (ed_names.c), on the player's colour. A click selects the row
 * and brings the Inspector forward; Ctrl adds a row to the set or takes it out, Shift selects the rows from the last
 * one clicked, as ed_select.c's set of doodads and units holds them and the viewport shows them. A creep camp
 * (ed_camps.c) is a row of its own over its creeps, which follow it indented: its badge the number of its creeps on
 * its difficulty colour, its text its level and the level of what it drops; a click selects every creep of it.
 */
#include "ed_outliner.h"
#include "ed_agent.h"
#include "ed_camps.h"
#include "ed_doodad.h"
#include "ed_fit.h"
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
#define ED_OUT_INDENT 12.0f // pixels; how far a camp's creeps sit in from its row, so the group reads at a glance

static struct {
    char query[ED_OUTLINER_QUERY];
    int32_t filter;        /* -1: all, ED_OUT_LAST_AI, else edLayer_t */
    char last[ED_AGENT_TEXT]; /* ED_OUT_LAST_AI: the request's name, empty when there is none */
    ARRAY(edPick_t, rows); /* the rows, the matched records' layers and indices in the list's order */
    uint32_t room;         /* rows allocated */
    uint32_t total;        /* records of the shown layers, matched or not */
    int32_t anchor;        /* the row Shift selects from, the last one clicked; -1: none */
    float head;            /* pixels from the window's top to the list's, as the last frame laid them out */
} edo;

void Ed_OutlinerInit(void) { free(edo.rows), memset(&edo, 0, sizeof(edo)), edo.filter = edo.anchor = -1; }
void Ed_OutlinerSetQuery(cstring_t query) { snprintf(edo.query, sizeof(edo.query), "%s", query ? query : ""); }
void Ed_OutlinerSetFilter(int32_t layer_filter) { edo.filter = layer_filter; }
uint32_t Ed_OutlinerCount(void) { return ARRAY_COUNT(edo.rows); }

float Ed_OutlinerMinHeight(void) {
    struct nk_style_window const *s = &ed.nk->style.window;
    return edo.head + ED_OUT_MIN_ROWS * (ED_OUT_ROW_H + s->spacing.y) + 2 * s->group_padding.y + s->padding.y;
}

bool Ed_OutlinerRow(uint32_t i, edPick_t *pick) {
    if (i >= ARRAY_COUNT(edo.rows)) return false;
    *pick = edo.rows[i];
    return true;
}

/* A row's badge and text: a unit's owner badge (ed_names.c) and its type's palette name, a doodad's palette name, a
 * region's or a camera's own name. The Command Palette's search reads the same (ed_search.c). */
void Ed_OutFormat(edLayer_t layer, uint32_t index, char tag[8], char out[96]) {
    if (layer == ED_LAYER_CAMP) {
        edCamp_t const *c = &Ed_Camps()->camps[index];
        char label[ED_MAX_STRING];
        Ed_CampLabel(c, label);
        snprintf(tag, 8, "%u", MIN(c->count, 9999u));
        snprintf(out, 96, "%.95s", label);
    } else if (layer == LAYER_UNITS) {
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
    if (row.layer == ED_LAYER_CAMP) return Ed_CampColor(&Ed_Camps()->camps[row.index]);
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

/* Row n for a record or a camp, when the search is empty or matches its text. */
static uint32_t Ed_OutPush(uint32_t n, edLayer_t layer, uint32_t index) {
    char tag[8], label[96];
    if (edo.query[0] && (Ed_OutFormat(layer, index, tag, label), Edp_FuzzyScore(edo.query, label) < 0)) return n;
    edo.rows[n] = (edPick_t){ layer, (int32_t)index };
    return n + 1;
}

/* Last AI request: the records the newest AI request whose edits stand touched (ed_agent.c's card) that are still on
 * the map, each once, in the order it touched them; with a search only those whose text matches. A request that placed
 * a record and then moved it touched it twice; a record it deleted, or one deleted since, has no row. */
static void Ed_OutLastAI(void) {
    edAgentMarks_t m;
    uint32_t n = 0;
    edo.total = 0, ARRAY_COUNT(edo.rows) = 0, edo.last[0] = '\0';
    if (!ed.doc.open || !Ed_AgentLast(&m) || !Ed_OutRoom(m.count)) return;
    snprintf(edo.last, sizeof(edo.last), "%s", m.name);
    FOR_LOOP(i, m.count) {
        int32_t const at = Ed_AgentFind(&m.refs[i]);
        bool dup = at < 0;
        FOR_LOOP(k, n) dup = dup || (edo.rows[k].layer == m.refs[i].layer && edo.rows[k].index == at);
        if (!dup) edo.rows[n++] = (edPick_t){ m.refs[i].layer, at };
    }
    edo.total = n, n = 0;
    FOR_LOOP(i, edo.total) n = Ed_OutPush(n, edo.rows[i].layer, (uint32_t)edo.rows[i].index); /* n <= i: in place */
    ARRAY_COUNT(edo.rows) = n;
}

/* The rows of the shown layers, units first and doodads, the most numerous, last; with a search only the records
 * whose text matches it. The units that are no creep come first, then each camp's row and its creeps. */
static void Ed_OutRebuild(void) {
    if (edo.filter == ED_OUT_LAST_AI) return Ed_OutLastAI();
    static edLayer_t const order[4] = { LAYER_UNITS, LAYER_REGIONS, LAYER_CAMERAS, LAYER_DOODADS };
    edList_t const *lists[4] = { NULL };
    uint32_t n = 0;
    edCamps_t const *cs = Ed_Camps();
    uint32_t const camps = ARRAY_COUNT(cs->camps);
    edo.total = 0, ARRAY_COUNT(edo.rows) = 0;
    FOR_LOOP(k, ed.doc.open ? 4 : 0) {
        bool const shown = edo.filter >= 0 ? edo.filter == (int32_t)order[k] : ed.layers[order[k]];
        lists[k] = shown ? Ed_List(order[k]) : NULL;
        edo.total += lists[k] ? ARRAY_COUNT(lists[k]->recs) : 0;
    }
    if (!Ed_OutRoom(edo.total + camps)) return;
    FOR_LOOP(k, 4) {
        bool const units = order[k] == LAYER_UNITS && lists[k];
        FOR_LOOP(i, lists[k] ? ARRAY_COUNT(lists[k]->recs) : 0)
            if (!units || !camps || cs->of[i] < 0) n = Ed_OutPush(n, order[k], i);
        FOR_LOOP(c, units ? camps : 0) {
            n = Ed_OutPush(n, ED_LAYER_CAMP, c);
            FOR_LOOP(m, cs->camps[c].count) n = Ed_OutPush(n, LAYER_UNITS, cs->members[cs->camps[c].first + m]);
        }
    }
    ARRAY_COUNT(edo.rows) = n;
}

/* A camp's row is selected while every creep of it is. */
static bool Ed_OutSelected(edPick_t row) {
    edCamps_t const *cs = row.layer == ED_LAYER_CAMP ? Ed_Camps() : NULL;
    if (!cs) return Ed_Selected(row.layer, (uint32_t)row.index);
    FOR_LOOP(m, cs->camps[row.index].count)
        if (!Ed_Selected(LAYER_UNITS, cs->members[cs->camps[row.index].first + m])) return false;
    return true;
}

/* A camp's creeps as the set, its first creep the main object the Inspector shows (added last). */
static void Ed_OutCamp(uint32_t camp) {
    edCamps_t const *cs = Ed_Camps();
    edCamp_t const *c = &cs->camps[camp];
    Ed_SelNone();
    for (uint32_t m = c->count; m-- > 0;) Ed_SelAdd((edPick_t){ LAYER_UNITS, (int32_t)cs->members[c->first + m] });
}

/* A click on row i. Alone it selects the row's record; with Ctrl a doodad or unit joins the set or leaves it; with
 * Shift the rows from the last one clicked to this one become the set, or join it with Ctrl as well. A region or a
 * camera is selected alone, as the set holds neither. The Inspector comes forward on what was clicked. */
static void Ed_OutClick(int32_t i) {
    edPick_t const pick = edo.rows[i];
    SDL_Keymod const mod = SDL_GetModState();
    bool const ctrl = mod & KMOD_CTRL, shift = mod & KMOD_SHIFT, set = pick.layer < ED_SEL_LAYERS;
    ed.brush.tool = -1, edd.object = edu.object = -1;
    if (pick.layer == ED_LAYER_CAMP) {
        Ed_OutCamp((uint32_t)pick.index), edo.anchor = i;
    } else if (set && shift && edo.anchor >= 0 && edo.anchor < (int32_t)ARRAY_COUNT(edo.rows)) {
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

/* One row: zebra stripe, a camp's creeps indented, the badge (a unit's on its owner's colour with the owner's name as
 * its tooltip, a camp's on its difficulty colour) and the selectable text; a double-click also focuses the view on
 * it. */
static void Ed_OutRow(struct nk_context *nk, uint32_t i, float row_w) {
    edpTheme_t const *t = Edp_Theme();
    edPick_t const row = edo.rows[i];
    char tag[8], label[96], owner[ED_MAX_STRING];
    edCamps_t const *cs = Ed_Camps();
    bool const sel = Ed_OutSelected(row), unit = row.layer == LAYER_UNITS, camp = row.layer == ED_LAYER_CAMP;
    bool const member = unit && ARRAY_COUNT(cs->camps) && cs->of[row.index] >= 0, strong = unit || camp;
    float const in = member ? ED_OUT_INDENT : 0.0f;
    Ed_OutFormat(row.layer, (uint32_t)row.index, tag, label);
    float const cols[3] = { in, ED_OUT_TAG_W, MAX(80.0f, row_w - in - ED_OUT_TAG_W - 6.0f) };
    nk_layout_row(nk, NK_STATIC, ED_OUT_ROW_H, member ? 3 : 2, member ? cols : cols + 1);
    struct nk_command_buffer *cv = nk_window_get_canvas(nk);
    struct nk_rect const lb = nk_widget_bounds(nk); /* the row's left end, before the indent */
    if (i & 1) nk_fill_rect(cv, nk_rect(lb.x, lb.y, row_w, lb.h), 0.0f, Edp_ColorMix(t->surface, t->surface_alt, 0.5f));
    if (member) nk_spacing(nk, 1);
    struct nk_rect const tb = nk_widget_bounds(nk);
    struct nk_color const lc = Ed_OutRowColor(row);
    /* the badge's own widget test, not the bare rectangle under the pointer: a module window docked over the
     * Outliner (Ed_WorkspaceCenterRect is the whole width) once let its tooltip open over that window (#1497) */
    bool const tip = unit && nk_widget_is_hovered(nk);
    Edp_Badge(nk, tag, Edp_ColorAlpha(lc, strong ? (sel ? 150 : 80) : (sel ? 110 : 44)), sel || strong ? t->text : lc);
    if (unit) nk_fill_rect(cv, nk_rect(tb.x, tb.y, ED_OUT_STRIPE, tb.h), EDP_RADIUS_SM * 0.5f, lc);
    if (tip)
        nk_tooltip(nk, Ed_OwnerName(((unitsFile_t const *)ed.doc.place[LAYER_UNITS])->units[row.index].player, owner));
    struct nk_rect const rb = nk_widget_bounds(nk);
    bool const dbl = nk_input_is_mouse_click_in_rect(&nk->input, NK_BUTTON_DOUBLE, rb);
    nk_bool chosen = sel;
    if (nk_selectable_label(nk, label, NK_TEXT_LEFT, &chosen)) Ed_OutClick((int32_t)i);
    if (dbl && camp) Ed_OutCamp((uint32_t)row.index), Ed_CmdViewSelection();
    else if (dbl) Ed_SelNone(), ed.sel = row, Ed_CmdViewSelection();
}

void Ed_OutlinerPanelDraw(edpPanel_t *panel, struct nk_context *nk, struct nk_rect bounds) {
    (void)panel;
    edpTheme_t const *t = Edp_Theme();
    Ed_OutRebuild();
    nk_flags const fl = NK_WINDOW_NO_SCROLLBAR | Ed_BarFlags(); /* flush in its dock, as every docked panel */
    if (nk_begin(nk, "ed_outliner", bounds, fl)) {
        Edp_SearchBox(nk, edo.query, sizeof(edo.query), "Filter scene...");
        /* AI: the Last AI request filter (docs/editor/outliner.md), what the Agent panel's newest standing card touched */
        static struct { cstring_t name, tip; int32_t f; } const tabs[6] = {
            { "All", "Every shown layer", -1 }, { "Unit", "Units", LAYER_UNITS }, { "Dood", "Doodads", LAYER_DOODADS },
            { "Reg", "Regions", LAYER_REGIONS }, { "Cam", "Cameras", LAYER_CAMERAS },
            { ED_OUT_AI_PILL, "Last AI request: the records it touched", ED_OUT_LAST_AI },
        };
        /* each pill its text's width and an equal share of the rest: six equal cells elided "Dood" to "Doo" */
        float const gap = nk->style.window.spacing.x;
        float text = 0;
        FOR_LOOP(i, 6) text += Ed_TextWidth(tabs[i].name);
        float const spare = MAX(0.0f, nk_window_get_content_region(nk).w - text - 5 * gap) / 6;
        nk_layout_row_begin(nk, NK_STATIC, 22.0f, 6);
        FOR_LOOP(i, 6) {
            nk_layout_row_push(nk, Ed_TextWidth(tabs[i].name) + spare);
            if (nk_widget_is_hovered(nk)) Ed_Tooltip(tabs[i].tip);
            if (Edp_ButtonPill(nk, tabs[i].name, edo.filter == tabs[i].f)) edo.filter = tabs[i].f;
        }
        nk_layout_row_end(nk);
        char num[32], hdr[ED_AGENT_TEXT + 64];
        uint32_t const count = ARRAY_COUNT(edo.rows);
        if (edo.query[0]) snprintf(num, sizeof(num), "%u of %u", count, edo.total); /* the rows shown, camps' too */
        else snprintf(num, sizeof(num), "%u items", edo.total); /* the records: a camp's row is none */
        if (edo.filter != ED_OUT_LAST_AI) snprintf(hdr, sizeof(hdr), "%s", num);
        else if (!edo.last[0]) snprintf(hdr, sizeof(hdr), "%s", ED_OUT_AI_NONE);
        else snprintf(hdr, sizeof(hdr), "Last AI request: %s (%s)", edo.last, num);
        nk_layout_row_dynamic(nk, 18.0f, 1);
        nk_label_colored(nk, hdr, NK_TEXT_LEFT, t->text_muted);
        /* whole rows in the room the window has left below the header: a height guessed from the dock's once ran
         * past the window's end, so the last row was cut and a list scrolled to its end showed none (#1343) */
        struct nk_panel const *l = nk->current->layout;
        float const pitch = ED_OUT_ROW_H + nk->style.window.spacing.y, chrome = 2 * nk->style.window.group_padding.y;
        float const top = l->at_y + l->row.height, room = l->bounds.y + l->bounds.h - nk->style.window.padding.y - top;
        float const list_h = MAX(1.0f, floorf((room - chrome) / pitch)) * pitch + chrome;
        edo.head = top - bounds.y;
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
