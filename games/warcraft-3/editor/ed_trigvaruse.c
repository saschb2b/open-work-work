/*
 * ed_trigvaruse.c - the Variables dialog's uses (ed_trigvaruse.h). The counts and the uses come from the triggers'
 * one walk (ed_trigrefs.c). Deleting a variable still in use asks World Editor's question,
 * WESTRING_WARNING_DISABLEVARIABLETRIGGERS ("The variable '%s' is still in use.|nDeleting this object will disable all
 * trigger functions using it.|n|nContinue with delete?"), with the uses listed under it, and Yes disables those
 * functions and names them in the Console under WESTRING_WARNING_TRIGFUNCSDISABLED, as World Editor lists the
 * triggers; the delete went through without a word, and the script then failed its check on the missing global.
 */
#include "ed_trigvaruse.h"
#include "ed_trigger_local.h"
#include "ed_trigrefs.h"
#include "ed_trigsearch.h"
#include "ed_console.h"
#include "ed_escape.h"
#include "ed_object.h"
#include "ed_ownstr.h"

#define ED_TVU_REFS 64       // uses the question lists; the count goes on past them
#define ED_TVU_LINES 4       // lines of World Editor's question shown: 1.29.2's has 4, the third empty
#define ED_TVU_W 520.0f      // pixels; the question's width
#define ED_TVU_LIST 160.0f   // pixels; its list of uses
#define ED_TVU_PAD 12.0f     // pixels; around the lines and the list
#define ED_TVU_LINE 18.0f    // pixels; a line of the question
#define ED_TVU_BOTTOM 44.0f  // pixels; below the list: [OKCancelButtons]' row
#define ED_TVU_FIND 120.0f   // pixels; the Find References button in the toolbar row
#define ED_TVU_PLACE 0.32f   // of the list's width: the trigger's name, the rest the use

/* World Editor's two texts and the editor's own. */
typedef enum { TU_ASK, TU_DISABLED, TU_USES, TU_FILTER, TU_FIND, TU_RENAMED, TU_COUNT } edTvuString_t;

static cstring_t const ed_tvu_we[TU_USES] = {
    [TU_ASK] = "WESTRING_WARNING_DISABLEVARIABLETRIGGERS",
    [TU_DISABLED] = "WESTRING_WARNING_TRIGFUNCSDISABLED",
};

static cstring_t const ed_tvu_own[TU_COUNT - TU_USES] = {
    "OWWSTRING_VARS_USES",
    "OWWSTRING_VARS_FILTER",
    "OWWSTRING_REFS_FIND",
    "OWWSTRING_VARS_RENAMED",
};

static struct {
    char text[TU_COUNT][ED_MAX_STRING];
    bool read, asking;
    char name[ED_MAX_STRING];  /* the variable the question is about */
    edTrigRef_t refs[ED_TVU_REFS];
    uint32_t count;
    char filter[ED_MAX_STRING];
} edtu;

static void Ed_TvuRead(void) {
    if (edtu.read) return;
    FOR_LOOP(i, TU_USES) Ed_Resolve(Ed_Strings(), ed_tvu_we[i], edtu.text[i]);
    Ed_OwnStrings(ed_tvu_own, TU_COUNT - TU_USES, edtu.text + TU_USES), edtu.read = true;
}

/* A map opened: World Editor's strings are read again, as the edition's may differ (War3xLocal.mpq's). */
void Ed_TvUseReset(void) { edtu.asking = edtu.read = false, edtu.filter[0] = '\0'; }
bool Ed_TvUseAsking(void) { return edtu.asking; }

bool Ed_TvUseAsk(uint32_t var) {
    if (var >= ARRAY_COUNT(edt.t.vars) || !edt.t.vars[var].name || !Ed_TrigVarUses(var)) return false;
    snprintf(edtu.name, sizeof(edtu.name), "%s", edt.t.vars[var].name);
    edtu.count = Ed_TrigRefsCollect(edtu.name, edtu.refs, ED_TVU_REFS);
    return edtu.asking = edtu.count > 0;
}

/* text with its %s as the variable's name, cut at each |n into lines; how many. */
static uint32_t Ed_TvuLines(cstring_t text, char (*out)[2 * ED_MAX_STRING]) {
    uint32_t n = 0;
    for (; *text && n < ED_TVU_LINES; n++) {
        cstring_t const br = strstr(text, "|n"), end = br ? br : text + strlen(text);
        cstring_t const arg = strstr(text, "%s"), at = arg && arg < end ? arg : end;
        snprintf(out[n], sizeof(*out), "%.*s%s%.*s", (int)(at - text), text, at < end ? edtu.name : "",
                 (int)(at < end ? end - at - 2 : 0), at < end ? at + 2 : "");
        text = br ? br + 2 : end;
    }
    if (*text) fprintf(stderr, "editor: %s has more than %d lines; the rest is not shown\n", ed_tvu_we[TU_ASK], ED_TVU_LINES);
    return n;
}

/* Yes: the functions disabled, and the Console names them under World Editor's notice, each row opening its place. */
static void Ed_TvuDisable(void) {
    /* row: a trigger's name (as long as a string the editor keeps) and the use; the Console keeps its line of it */
    char lines[ED_TVU_LINES][2 * ED_MAX_STRING], row[ED_MAX_STRING + ED_REFS_ROW + 2];
    uint32_t const off = Ed_TrigRefsDisable(edtu.name), n = Ed_TvuLines(edtu.text[TU_DISABLED], lines);
    FOR_LOOP(i, n) if (lines[i][0]) Ed_ConsoleLog(EDP_TOAST_WARNING, lines[i]);
    FOR_LOOP(i, MIN(edtu.count, (uint32_t)ED_TVU_REFS)) {
        edTrigRef_t const *r = &edtu.refs[i];
        cstring_t const where = r->trig >= 0 ? edt.t.triggers[r->trig].name : edt.text[TS_CODE];
        snprintf(row, sizeof(row), "%.*s: %s", ED_MAX_STRING - 1, where ? where : "", r->row);
        Ed_ConsoleLogAt(EDP_TOAST_WARNING, row, Ed_TrigGoto, r->trig, r->func);
    }
    fprintf(stderr, "editor: deleting variable %s disabled %u functions using it\n", edtu.name, off);
}

int Ed_TvUseDraw(void) {
    struct nk_context *nk = ed.nk;
    char lines[ED_TVU_LINES][2 * ED_MAX_STRING];
    int ret = -1;
    Ed_TvuRead();
    uint32_t const n = Ed_TvuLines(edtu.text[TU_ASK], lines);
    float const w = ED_TVU_W, p = ED_TVU_PAD, top = p + (float)n * ED_TVU_LINE + p / 2, h = top + ED_TVU_LIST + ED_TVU_BOTTOM;
    bool const up = Ed_DialogBegin("variable_inuse", Ed_Text(S_APPNAME), w, h);
    if (up) {
        FOR_LOOP(i, n) Ed_Put(p, p + (float)i * ED_TVU_LINE, w - 2 * p, ED_TVU_LINE), nk_label(nk, lines[i], NK_TEXT_LEFT);
        Ed_Put(p, top, w - 2 * p, ED_TVU_LIST);
        if (nk_group_begin(nk, "variable_inuse_list", NK_WINDOW_BORDER)) {
            float const lw = nk_window_get_content_region(nk).w;
            FOR_LOOP(i, MIN(edtu.count, (uint32_t)ED_TVU_REFS)) {
                edTrigRef_t const *r = &edtu.refs[i];
                nk_layout_row(nk, NK_STATIC, (float)ed.lay[LAY_LABEL].height, 2, (float[]){ lw * ED_TVU_PLACE, lw * (1.0f - ED_TVU_PLACE) });
                nk_label(nk, r->trig >= 0 ? edt.t.triggers[r->trig].name : edt.text[TS_CODE], NK_TEXT_LEFT);
                nk_label(nk, r->row, NK_TEXT_LEFT);
            }
            nk_group_end(nk);
        }
        int hit = Ed_Buttons(w, h, (edString_t[]){ S_YES, S_NO }, 2);
        if (hit < 0 && Ed_Escaped()) hit = 1; /* Escape is No, as in World Editor's message box */
        if (hit == 0) Ed_TvuDisable();
        if (hit >= 0) edtu.asking = false, ret = hit == 0;
    }
    Ed_DialogEnd(up);
    return ret;
}

void Ed_TvUseBar(float x, float y, float w, float h, int32_t sel) {
    bool const can = sel >= 0 && (uint32_t)sel < ARRAY_COUNT(edt.t.vars) && edt.t.vars[sel].name;
    Ed_TvuRead();
    Ed_Put(x, y, MAX(40.0f, w - ED_TVU_FIND - 4.0f), h);
    Ed_TrigSearchField(edtu.filter, sizeof(edtu.filter), edtu.text[TU_FILTER]);
    Ed_Put(x + w - ED_TVU_FIND, y, ED_TVU_FIND, h);
    if (!can) Ed_Grey(true);
    bool const hit = nk_button_label(ed.nk, edtu.text[TU_FIND]) && can;
    if (!can) Ed_Grey(false);
    if (hit) ed.dialog = DLG_NONE, Ed_TrigRefsFind(edt.t.vars[sel].name);
}

void Ed_TvUseRenamed(cstring_t was, cstring_t now, uint32_t uses) {
    Ed_TvuRead();
    snprintf(ed.status, sizeof(ed.status), edtu.text[TU_RENAMED], was, now, uses);
    Ed_ConsoleLog(EDP_TOAST_INFO, ed.status);
}

bool Ed_TvUseShown(uint32_t var) { return var < ARRAY_COUNT(edt.t.vars) && Ed_TrigHolds(edt.t.vars[var].name, edtu.filter); }
cstring_t Ed_TvUseHead(void) { return Ed_TvuRead(), edtu.text[TU_USES]; }
void Ed_TvUseCount(uint32_t var, char *out, size_t size) { snprintf(out, size, "%u", Ed_TrigVarUses(var)); }
