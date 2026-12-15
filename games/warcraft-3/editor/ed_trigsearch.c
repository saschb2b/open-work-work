/*
 * ed_trigsearch.c - searching in the Trigger Editor (ed_trigsearch.h, docs/editor/trigger-search.md). The tree's
 * filter keeps a trigger whose name, or whose category's name, holds the typed text, case aside: a filter that hides
 * rows has to be predictable, so it matches words, not scattered letters. The function picker ranks every function
 * of the dialog's kind by Edp_FuzzyScore over its list name, its words and its key, best first, so "crunit" finds
 * "Unit - Create Units" and "TriggerRegisterTimerEvent" finds the timer event by its script name.
 */
#include "ed_trigsearch.h"
#include "ed_trigger_local.h"
#include "ed_ownstr.h"
#include "editor/edp.h"
#include <ctype.h>

#define ED_TS_QUERY 64      // bytes; the filter's and the picker's fields
#define ED_TS_FIELD 22.0f   // pixels; the picker's field, a row of the function dialog
#define ED_TS_GAP 4.0f      // pixels; between the picker's field and its list
#define ED_TS_NAME 0.45f    // of the picker list's width: the function's name, the rest its words

/* The fields' hints (UI\OpenWorkWorkEditStrings.txt). */
typedef enum { TSS_FILTER, TSS_PICK, TSS_COUNT } edTsString_t;

static cstring_t const ed_ts_keys[TSS_COUNT] = {
    [TSS_FILTER] = "OWWSTRING_TRIG_FILTER",
    [TSS_PICK] = "OWWSTRING_TRIG_PICK",
};

static struct {
    char text[TSS_COUNT][ED_MAX_STRING];
    bool read;
    char filter[ED_TS_QUERY];
    bool typing;
    char query[ED_TS_QUERY], last[ED_TS_QUERY]; /* the picker's field, and what the order was ranked for */
    uint32_t *order, shown, rows;               /* matches best first, how many, of how many */
    int32_t *score;                             /* the block value picker can include every unit in a map */
    bool focus;                                 /* the field takes the keyboard on its next frame */
    int32_t scroll;                             /* the place in the list it scrolls to this frame, -1 none */
    int32_t reveal;                             /* the row the dialog opened on, scrolled to once ranked */
} edts = { .scroll = -1, .reveal = -1 };

static void Ed_TsRead(void) {
    if (!edts.read) Ed_OwnStrings(ed_ts_keys, TSS_COUNT, edts.text), edts.read = true;
}

bool Ed_TrigHolds(cstring_t hay, cstring_t needle) {
    size_t const n = strlen(needle);
    for (cstring_t p = hay ? hay : ""; *p; p++) {
        size_t i = 0;
        while (i < n && p[i] && tolower((unsigned char)p[i]) == tolower((unsigned char)needle[i])) i++;
        if (i == n) return true;
    }
    return !n;
}

bool Ed_TrigFilterBox(void) {
    struct nk_window const *win = ed.nk->current;
    nk_hash const seq = win->edit.seq;
    Ed_TsRead();
    Edp_SearchBox(ed.nk, edts.filter, sizeof(edts.filter), edts.text[TSS_FILTER]);
    edts.typing = win->edit.active && win->edit.name == seq;
    return edts.filter[0] != '\0';
}

bool Ed_TrigFilterMatch(cstring_t name) { return Ed_TrigHolds(name, edts.filter); }

nk_flags Ed_TrigSearchField(char *buf, size_t size, cstring_t hint) {
    struct nk_context *nk = ed.nk;
    struct nk_rect const box = nk_widget_bounds(nk);
    nk_flags const fl = nk_edit_string_zero_terminated(nk, NK_EDIT_FIELD, buf, (int)size, NULL);
    if (!buf[0] && !(fl & NK_EDIT_ACTIVE))
        nk_draw_text(nk_window_get_canvas(nk), nk_rect(box.x + 6, box.y + 3, box.w - 8, box.h - 4), hint, (int)strlen(hint),
                     nk->style.font, nk_rgba(0, 0, 0, 0), Edp_Theme()->text_muted);
    return fl;
}
bool Ed_TrigFilterTyping(void) { return edts.typing; }
void Ed_TrigFilterReset(void) {
    edts.filter[0] = '\0', edts.typing = false;
    free(edts.order), free(edts.score), edts.order = NULL, edts.score = NULL;
}

bool Ed_TrigPickMatches(void) { return edts.shown > 0; }

void Ed_TrigPickOpen(int32_t cur) {
    edts.query[0] = edts.last[0] = '\0', edts.rows = UINT32_MAX, edts.focus = true, edts.scroll = -1, edts.reveal = cur;
}

static int Ed_TsCmp(void const *a, void const *b) {
    uint32_t const x = *(uint32_t const *)a, y = *(uint32_t const *)b;
    return edts.score[x] != edts.score[y] ? (edts.score[y] > edts.score[x] ? 1 : -1) : (x > y) - (x < y);
}

/* The rows that match the field, best first; all of them in their order for an empty one. */
static void Ed_TsRank(edTrigPickRow_t const *rows, uint32_t count) {
    edts.shown = 0;
    if (edts.rows != count) {
        free(edts.order), free(edts.score);
        edts.order = calloc(count, sizeof(*edts.order)), edts.score = calloc(count, sizeof(*edts.score));
        if (count && (!edts.order || !edts.score))
            return Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory ranking %u trigger choices", count);
    }
    FOR_LOOP(i, count) {
        int32_t const s = MAX(Edp_FuzzyScore(edts.query, rows[i].name), MAX(Edp_FuzzyScore(edts.query, rows[i].words), Edp_FuzzyScore(edts.query, rows[i].key)));
        if (s >= 0) edts.score[i] = edts.query[0] ? s : 0, edts.order[edts.shown++] = i;
    }
    if (edts.shown) qsort(edts.order, edts.shown, sizeof(*edts.order), Ed_TsCmp);
    snprintf(edts.last, sizeof(edts.last), "%s", edts.query), edts.rows = count;
}

/* Up and Down in the field move the choice through the list. */
static int32_t Ed_TsStep(int32_t cur) {
    struct nk_input const *in = &ed.nk->input;
    int32_t const step = nk_input_is_key_pressed(in, NK_KEY_DOWN) ? 1 : nk_input_is_key_pressed(in, NK_KEY_UP) ? -1 : 0;
    uint32_t at = 0;
    if (!step || !edts.shown) return -1;
    while (at < edts.shown && (int32_t)edts.order[at] != cur) at++;
    at = at == edts.shown ? 0 : (uint32_t)MIN(MAX((int32_t)at + step, 0), (int32_t)edts.shown - 1);
    return edts.scroll = (int32_t)at, (int32_t)edts.order[at];
}

int32_t Ed_TrigPickDraw(edTrigPickRow_t const *rows, uint32_t count, int32_t cur, struct nk_rect r) {
    struct nk_context *nk = ed.nk;
    struct nk_mouse_button const *left = &nk->input.mouse.buttons[NK_BUTTON_LEFT];
    float const lab = (float)ed.lay[LAY_LABEL].height, lh = r.h - ED_TS_FIELD - ED_TS_GAP;
    int32_t chose = -1;
    Ed_TsRead();
    Ed_Put(r.x, r.y, r.w, ED_TS_FIELD);
    if (edts.focus) {
        /* A literal and the search field share the same Nuklear edit index. Its old selection would point
         * outside the new empty search string when switching to the choice list. */
        nk->current->edit.cursor = nk->current->edit.sel_start = nk->current->edit.sel_end = 0;
        if (!(left->clicked && left->down)) nk_edit_focus(nk, NK_EDIT_FIELD), edts.focus = false;
    }
    nk_flags const fl = Ed_TrigSearchField(edts.query, sizeof(edts.query), edts.text[TSS_PICK]);
    if (strcmp(edts.last, edts.query) || edts.rows != count) {
        bool const typed = strcmp(edts.last, edts.query) != 0;
        Ed_TsRank(rows, count);
        if (typed && edts.query[0] && edts.shown) chose = (int32_t)edts.order[0], edts.scroll = 0;
    }
    if (fl & NK_EDIT_ACTIVE && chose < 0) chose = Ed_TsStep(cur);
    if (edts.reveal >= 0) { /* the function the dialog opened on, where it stands in the list */
        uint32_t at = 0;
        while (at < edts.shown && (int32_t)edts.order[at] != edts.reveal) at++;
        edts.scroll = at < edts.shown ? (int32_t)at : -1, edts.reveal = -1;
    }
    Ed_Put(r.x, r.y + ED_TS_FIELD + ED_TS_GAP, r.w, lh);
    if (nk_group_begin(nk, "te_pick", NK_WINDOW_BORDER)) {
        float const w = nk_window_get_content_region(nk).w;
        FOR_LOOP(k, edts.shown) {
            edTrigPickRow_t const *row = &rows[edts.order[k]];
            bool const on = (int32_t)edts.order[k] == cur;
            /* A preset or a named map object has just a name. Nuklear requires a nonempty selectable. */
            if (!*row->words) {
                nk_layout_row_dynamic(nk, lab, 1);
                if (nk_select_label(nk, row->name, NK_TEXT_LEFT, on) != on) chose = (int32_t)edts.order[k];
                continue;
            }
            nk_layout_row(nk, NK_STATIC, lab, 2, (float[]){ w * ED_TS_NAME, w * (1.0f - ED_TS_NAME) });
            if (nk_select_label(nk, row->name, NK_TEXT_LEFT, on) != on) chose = (int32_t)edts.order[k];
            /* The example sentence is often the only recognizable part. Both halves select the same row. */
            nk_style_push_color(nk, &nk->style.selectable.text_normal, Edp_Theme()->text_muted);
            if (nk_select_label(nk, row->words, NK_TEXT_LEFT, on) != on) chose = (int32_t)edts.order[k];
            nk_style_pop_color(nk);
        }
        nk_group_end(nk);
    }
    if (edts.scroll >= 0) Ed_TuiScroll("te_pick", (uint32_t)edts.scroll, lh), edts.scroll = -1;
    return chose;
}
