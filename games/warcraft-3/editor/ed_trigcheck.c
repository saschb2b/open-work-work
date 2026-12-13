/*
 * ed_trigcheck.c - the triggers war3map.j cannot be written from (ed_trigcheck.h, docs/editor/trigger-check.md). The
 * generator's own test, W3_JassGuiFits, run on each top-level function of each written GUI trigger alone (it tests
 * them one by one, so this names every one that fails, where the save stopped at the first and said it on stderr).
 * Worked out once per change of the triggers, for the tree's marks, the Console and the question before a save.
 */
#include "ed_trigcheck.h"
#include "ed_trigger_local.h"
#include "ed_trigrefs.h"
#include "ed_console.h"
#include "ed_ownstr.h"
#include "ed_fit.h"
#include "ed_escape.h"
#include "ed_folder.h"
#include "games/warcraft-3/common/w3_jassgen_local.h" /* W3_JassGuiFits */

#define ED_CHECK_MAX 64      // problems kept and listed; the count goes on past them
#define ED_CHECK_DLG_W 560.0f // pixels; the question's width, as wide as the function dialog
#define ED_CHECK_DLG_H 320.0f // pixels; its height: the message, the list and the buttons
#define ED_CHECK_PAD 12.0f   // pixels; the gap around the message and the list
#define ED_CHECK_MSG 40.0f   // pixels; the message's two lines
#define ED_CHECK_BOTTOM 44.0f // pixels; below the list: [OKCancelButtons]' row
#define ED_CHECK_PLACE 0.32f // of the list's width: the trigger's name column, the rest the reason

/* The check's own texts (UI\OpenWorkWorkEditStrings.txt). */
typedef enum { CK_TITLE, CK_SAVE, CK_TEST, CK_ROW, CK_STATUS, CK_MARK, CK_STR_COUNT } edCheckString_t;

static cstring_t const ed_check_keys[CK_STR_COUNT] = {
    [CK_TITLE] = "OWWSTRING_TRIGCHECK_TITLE",
    [CK_SAVE] = "OWWSTRING_TRIGCHECK_SAVE",
    [CK_TEST] = "OWWSTRING_TRIGCHECK_TEST",
    [CK_ROW] = "OWWSTRING_TRIGCHECK_ROW",
    [CK_STATUS] = "OWWSTRING_TRIGCHECK_STATUS",
    [CK_MARK] = "OWWSTRING_TRIGCHECK_MARK",
};

/* What Yes goes on with: the action the question stopped. */
typedef enum { CK_AGAIN_SAVE, CK_AGAIN_SAVEAS, CK_AGAIN_TEST } edCheckAgain_t;

/* The problems as of the triggers' gen and edits (a problem is a place: trig, func and the reason in row), the
 * question's state, and the point of the history the editor last asked at. */
static struct {
    char text[CK_STR_COUNT][ED_MAX_STRING];
    bool read;
    edTrigRef_t probs[ED_CHECK_MAX];
    uint32_t count, gen, edits;
    bool asking, warned;
    edCheckAgain_t again;
    uint32_t wdone, wedits;
    PATHSTR path, target; /* the Save As under way's map path; the one Yes saves at */
} edk = { .gen = UINT32_MAX };

static void Ed_CheckRead(void) {
    if (!edk.read) Ed_OwnStrings(ed_check_keys, CK_STR_COUNT, edk.text), edk.read = true;
}

void Ed_TrigCheckReset(void) { edk.gen = UINT32_MAX, edk.count = 0, edk.asking = edk.warned = false; }

/* Function i of g, if the generator has no form for it: the reason, without the "trigger <name>'s " it opens with. */
static bool Ed_CheckFunc(wtgTrigger_t const *g, uint32_t i, char *why, size_t size) {
    char lead[ED_REFS_ROW];
    wtgTrigger_t one = *g;
    one.funcs = &g->funcs[i], ARRAY_COUNT(one.funcs) = 1;
    if (W3_JassGuiFits(&one, &edt.data, why, size)) return false;
    size_t const n = (size_t)snprintf(lead, sizeof(lead), "trigger %s's ", g->name ? g->name : "");
    if (!strncmp(why, lead, n)) memmove(why, why + n, strlen(why + n) + 1);
    return true;
}

/* The problems again when the triggers changed. Only what the script writes is checked: an enabled GUI trigger. */
static void Ed_CheckRun(void) {
    if (!edt.have) return (void)(edk.count = 0);
    if (edk.gen == edt.gen && edk.edits == edt.edits) return;
    edk.count = 0, edk.gen = edt.gen, edk.edits = edt.edits;
    FOR_LOOP(t, ARRAY_COUNT(edt.t.triggers)) {
        wtgTrigger_t const *g = &edt.t.triggers[t];
        if (!g->enabled || g->comment || g->custom) continue;
        FOR_LOOP(i, ARRAY_COUNT(g->funcs)) {
            char why[ED_REFS_ROW];
            if (!Ed_CheckFunc(g, i, why, sizeof(why))) continue;
            if (edk.count < ED_CHECK_MAX) {
                edTrigRef_t *p = &edk.probs[edk.count];
                *p = (edTrigRef_t){ .trig = (int32_t)t, .func = (int32_t)i, .hits = 1 };
                Ed_TrigFuncPlace(g, i, p->row, sizeof(p->row));
                size_t const k = strlen(p->row);
                snprintf(p->row + k, sizeof(p->row) - k, ": %s", why);
            }
            edk.count++;
        }
    }
}

cstring_t Ed_TrigCheckBadge(int32_t trig) {
    Ed_CheckRun();
    FOR_LOOP(i, MIN(edk.count, (uint32_t)ED_CHECK_MAX)) if (edk.probs[i].trig == trig) return edk.probs[i].row;
    return NULL;
}

void Ed_TrigCheckMark(cstring_t badge) {
    struct nk_context *nk = ed.nk;
    Ed_CheckRead();
    nk_layout_row_push(nk, Ed_TextWidth(edk.text[CK_MARK]) + 2 * nk->style.text.padding.x);
    struct nk_rect const b = nk_widget_bounds(nk);
    nk_label_colored(nk, edk.text[CK_MARK], NK_TEXT_CENTERED, Edp_Theme()->danger);
    if (nk_input_is_mouse_hovering_rect(&nk->input, b)) Ed_Tooltip(badge);
}

/* "Trigger Spawn, Action 3: ..." for problem p. */
static void Ed_CheckRow(edTrigRef_t const *p, char *out, size_t size) {
    Ed_CheckRead();
    snprintf(out, size, edk.text[CK_ROW], edt.t.triggers[p->trig].name ? edt.t.triggers[p->trig].name : "", p->row);
}

uint32_t Ed_TrigCheckLog(void) {
    char row[ED_CONSOLE_LINE];
    Ed_CheckRun();
    FOR_LOOP(i, MIN(edk.count, (uint32_t)ED_CHECK_MAX)) {
        Ed_CheckRow(&edk.probs[i], row, sizeof(row));
        Ed_ConsoleLogAt(EDP_TOAST_WARNING, row, Ed_TrigGoto, edk.probs[i].trig, edk.probs[i].func);
    }
    return edk.count;
}

void Ed_TrigCheckSaveAs(cstring_t path) { snprintf(edk.path, sizeof(edk.path), "%s", path); }

bool Ed_TrigCheckReady(bool test) {
    char status[ED_MAX_STRING];
    PATHSTR as;
    snprintf(as, sizeof(as), "%s", edk.path), edk.path[0] = '\0'; /* one save's: the next may be a Ctrl+S */
    if (!Ed_TrigStale()) return true;
    Ed_CheckRun();
    if (!edk.count || (edk.warned && edk.wdone == ed.doc.done && edk.wedits == edt.edits)) {
        /* asked here already: the save goes on, and a question still up (the agent's second ed_save) goes */
        if (edk.asking && ed.dialog == DLG_TRIGGER) ed.dialog = DLG_NONE;
        return edk.asking = false, true;
    }
    edk.warned = true, edk.wdone = ed.doc.done, edk.wedits = edt.edits;
    /* Save As's path from Ed_TrigCheckSaveAs: the agent's ed_saveas has no Save As dialog to say it */
    edk.again = test ? CK_AGAIN_TEST : as[0] ? CK_AGAIN_SAVEAS : CK_AGAIN_SAVE;
    snprintf(edk.target, sizeof(edk.target), "%s", as);
    edk.asking = true, ed.dialog = DLG_TRIGGER;
    Ed_TrigCheckLog();
    snprintf(status, sizeof(status), edk.text[CK_STATUS], edk.count);
    snprintf(ed.status, sizeof(ed.status), "%s", status);
    Ed_ConsoleLog(EDP_TOAST_WARNING, status);
    return false;
}

bool Ed_TrigCheckAsking(void) { return edk.asking && ed.dialog == DLG_TRIGGER; }

/* Yes: the action the question stopped, which goes on now (Ed_TrigCheckReady asked at this point already), a Save As
 * at its own path, remembered as the Save As dialog remembers it; a save that waited for Open, New or Exit goes on to
 * it. No: nothing, and what waited for the save waits no more. */
static void Ed_CheckAnswer(bool yes) {
    edAfter_t const after = ed.after;
    edk.asking = false, ed.dialog = DLG_NONE;
    if (!yes) ed.after = AFTER_NONE;
    else if (edk.again == CK_AGAIN_TEST) Ed_TestPlay();
    else {
        bool const as = edk.again == CK_AGAIN_SAVEAS, saved = as ? Ed_SaveAs(edk.target) : Ed_Save();
        if (saved && as) Ed_FolderRemember(ED_FOLDER_SAVE, edk.target);
        if (saved && after != AFTER_NONE) Ed_Ask(after);
    }
}

/* The question: how many functions do not reach the script, the list of them (a row opens its function in the
 * Trigger Editor, closing the question) and Yes, No. */
void Ed_TrigCheckDialog(void) {
    struct nk_context *nk = ed.nk;
    float const w = ED_CHECK_DLG_W, h = ED_CHECK_DLG_H, p = ED_CHECK_PAD, top = p + ED_CHECK_MSG + p / 2;
    char msg[ED_MAX_STRING];
    int32_t pick = -1;
    Ed_CheckRead();
    bool const up = Ed_DialogBegin("trigcheck", edk.text[CK_TITLE], w, h);
    if (up) {
        snprintf(msg, sizeof(msg), edk.text[edk.again == CK_AGAIN_TEST ? CK_TEST : CK_SAVE], edk.count);
        Ed_Put(p, p, w - 2 * p, ED_CHECK_MSG), nk_label_wrap(nk, msg);
        Ed_Put(p, top, w - 2 * p, h - top - ED_CHECK_BOTTOM);
        if (nk_group_begin(nk, "trigcheck_list", NK_WINDOW_BORDER)) {
            float const lw = nk_window_get_content_region(nk).w;
            FOR_LOOP(i, MIN(edk.count, (uint32_t)ED_CHECK_MAX)) {
                edTrigRef_t const *r = &edk.probs[i];
                nk_layout_row(nk, NK_STATIC, (float)ed.lay[LAY_LABEL].height, 2, (float[]){ lw * ED_CHECK_PLACE, lw * (1.0f - ED_CHECK_PLACE) });
                /* both cells drawn, so a click on either picks the row: || would skip the second's drawing */
                bool const name = nk_select_label(nk, edt.t.triggers[r->trig].name, NK_TEXT_LEFT, nk_false);
                bool const use = nk_select_label(nk, r->row, NK_TEXT_LEFT, nk_false);
                if (name || use) pick = (int32_t)i;
            }
            nk_group_end(nk);
        }
        int hit = Ed_Buttons(w, h, (edString_t[]){ S_YES, S_NO }, 2);
        if (hit < 0 && Ed_Escaped()) hit = 1; /* Escape is No: the save waits */
        if (hit >= 0) Ed_CheckAnswer(hit == 0);
        else if (pick >= 0) edk.asking = false, ed.dialog = DLG_NONE, ed.after = AFTER_NONE, Ed_TrigGoto(edk.probs[pick].trig, edk.probs[pick].func);
    }
    Ed_DialogEnd(up);
}
