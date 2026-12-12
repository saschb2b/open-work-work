/*
 * ed_trigrefs.c - Find References in the triggers (ed_trigrefs.h, docs/editor/trigger-references.md). One walk over
 * every trigger's functions, their parameters, the calls nested in them, array indices and the functions nested in
 * blocks, and over the words of each custom-text trigger and the custom script code, serves four tools: the
 * References tab, the Variables dialog's use counts, rename and the list Delete shows. A GUI parameter holds a global
 * variable by its name (HeroGold), a generated global by its JASS name (gg_rct_Spawn), an object id as its four
 * characters; JASS text writes the variable as udg_HeroGold and the id as 'hfoo', so each name is looked for in both
 * forms.
 */
#include "ed_trigrefs.h"
#include "ed_trigger_local.h"
#include "ed_ownstr.h"
#include "ed_trigfuncs.h"
#include "ed_workspace.h"
#include "editor/edp_inspect.h"
#include "games/warcraft-3/common/w3_jassgen_local.h" /* W3_VarName: a trigger's gg_trg_ global as the script names it */
#include <ctype.h>

#define ED_REFS_MAX 512     // places the References tab lists; BlizzardTD's most used variable has about 200
#define ED_REFS_QUERY 96    // bytes; the References tab's name field
#define ED_REFS_JASS 104    // bytes; a name as JASS writes it: udg_ and the name
#define ED_REFS_PLACE 0.30f // of the tab's width: the trigger's name column, the rest the use
#define ED_REFS_LINE 120    // bytes of a text's line a row shows

/* The tab's own texts (UI\OpenWorkWorkEditStrings.txt). */
typedef enum { RS_TITLE, RS_HINT, RS_COUNT, RS_NONE, RS_CODE, RS_LINE, RS_EVENT, RS_CONDITION, RS_ACTION, RS_FIND, RS_STR_COUNT } edRefsString_t;

static cstring_t const ed_refs_keys[RS_STR_COUNT] = {
    [RS_TITLE] = "OWWSTRING_REFS_TITLE",
    [RS_HINT] = "OWWSTRING_REFS_HINT",
    [RS_COUNT] = "OWWSTRING_REFS_COUNT",
    [RS_NONE] = "OWWSTRING_REFS_NONE",
    [RS_CODE] = "OWWSTRING_REFS_CODE",
    [RS_LINE] = "OWWSTRING_REFS_LINE",
    [RS_EVENT] = "OWWSTRING_TRIG_EVENT",
    [RS_CONDITION] = "OWWSTRING_TRIG_CONDITION",
    [RS_ACTION] = "OWWSTRING_TRIG_ACTION",
    [RS_FIND] = "OWWSTRING_REFS_FIND",
};

/* What a walk does with a variable's use: count it (and any name's), give it the new name, or disable the function it
 * is in (World Editor's delete of a variable still in use). */
typedef enum { REF_FIND, REF_RENAME, REF_DISABLE } edRefMode_t;

/* What one walk looks for: name as a parameter holds it, the same in JASS (udg_ before a variable's), an object id's
 * quoted form, and for a rename the new name and its JASS. hits counts uses, off the functions a delete disabled. */
typedef struct {
    char name[ED_REFS_QUERY], jass[ED_REFS_JASS], id[8], to[ED_REFS_JASS], tojass[ED_REFS_JASS];
    edRefMode_t mode;
    uint32_t hits, off;
} edRefWalk_t;

static struct {
    char text[RS_STR_COUNT][ED_MAX_STRING];
    bool read;
    char query[ED_REFS_QUERY], shown[ED_REFS_QUERY]; /* the field, and the name the list is for */
    uint32_t gen, edits;                             /* the triggers the list and the counts are for */
    edTrigRef_t refs[ED_REFS_MAX];
    uint32_t count, hits;
    ARRAY(uint32_t, uses);                           /* edt.t.vars' use counts */
    uint32_t ugen, uedits, uvars;
    bool typing;
} edr = { .gen = UINT32_MAX, .ugen = UINT32_MAX };

static void Ed_RefsRead(void) {
    if (!edr.read) Ed_OwnStrings(ed_refs_keys, RS_STR_COUNT, edr.text), edr.read = true;
}

void Ed_TrigRefsReset(void) { edr.gen = edr.ugen = UINT32_MAX, edr.count = edr.hits = 0, edr.shown[0] = '\0'; }

static bool Ed_RefIdent(char c) { return isalnum((unsigned char)c) || c == '_'; }

/* Whole-word uses of word in the len bytes at s: neither neighbour is a letter, digit or underscore. */
static uint32_t Ed_RefWords(char const *s, uint32_t len, cstring_t word) {
    size_t const n = strlen(word);
    uint32_t hits = 0;
    for (uint32_t i = 0; n && i + n <= len; i++) {
        if (memcmp(s + i, word, n) || (i && Ed_RefIdent(s[i - 1]) && Ed_RefIdent(word[0]))) continue;
        if (i + n < len && Ed_RefIdent(s[i + n]) && Ed_RefIdent(word[n - 1])) continue;
        hits++, i += (uint32_t)n - 1;
    }
    return hits;
}

static bool Ed_RefIsVar(cstring_t name) {
    FOR_EACH_ARRAY(wtgVar_t, v, edt.t.vars) if (v->name && !strcmp(v->name, name)) return true;
    return false;
}

/* A walk for what was typed: 'hfoo' or hfoo, udg_Name or Name. */
static void Ed_RefSetup(edRefWalk_t *w, cstring_t typed) {
    size_t const len = strlen(typed);
    *w = (edRefWalk_t){ 0 };
    if (len == 6 && typed[0] == '\'' && typed[5] == '\'') snprintf(w->name, sizeof(w->name), "%.4s", typed + 1);
    else snprintf(w->name, sizeof(w->name), "%s", !strncmp(typed, "udg_", 4) && Ed_RefIsVar(typed + 4) ? typed + 4 : typed);
    snprintf(w->jass, sizeof(w->jass), "%s%s", Ed_RefIsVar(w->name) ? "udg_" : "", w->name);
    if (strlen(w->name) == 4) snprintf(w->id, sizeof(w->id), "'%.4s'", w->name);
}

static uint32_t Ed_RefFunc(edRefWalk_t *w, wtgFunc_t *f);
static char *Ed_RefReplace(char const *s, uint32_t len, cstring_t from, cstring_t to, uint32_t *outlen);

/* A string parameter's JASS (Custom Script's line, a comment) names a variable as udg_<name> and a generated global as
 * it is; any other name is a word of prose there (a text a player reads), not a use. */
static bool Ed_RefInCode(edRefWalk_t const *w) { return !strncmp(w->jass, "udg_", 4) || !strncmp(w->jass, "gg_", 3); }

/* A parameter's uses: its value (a call's is its function's name, counted there), the words of a string's JASS, its
 * nested call and its index. A rename gives a variable parameter of the old name the new one, and the JASS's
 * udg_<old> udg_<new>; only those count then. */
static uint32_t Ed_RefParam(edRefWalk_t *w, wtgParam_t *p) {
    bool const same = p->type != WTG_FUNCTION && p->value && !strcmp(p->value, w->name);
    bool const code = !same && p->type == WTG_STRING && p->value && Ed_RefInCode(w);
    uint32_t const words = code ? Ed_RefWords(p->value, (uint32_t)strlen(p->value), w->jass) : 0;
    uint32_t hits = same && (w->mode == REF_FIND || p->type == WTG_VARIABLE);
    if (hits && w->mode == REF_RENAME) {
        char *copy = strdup(w->to);
        if (copy) free(p->value), p->value = copy;
        else fprintf(stderr, "editor: out of memory renaming %s\n", w->name), hits = 0;
    }
    if (words && w->mode == REF_RENAME) {
        uint32_t n = 0;
        char *out = Ed_RefReplace(p->value, (uint32_t)strlen(p->value), w->jass, w->tojass, &n);
        if (out) free(p->value), p->value = out;
    }
    hits += words;
    if (p->call) hits += Ed_RefFunc(w, p->call);
    if (p->index) hits += Ed_RefParam(w, p->index);
    return hits;
}

/* A function's uses: its own name (looked for, not renamed), its parameters and the functions nested in it. A delete
 * disables the statement whose parameters use the variable, a call's use counting for the statement it is in. */
static uint32_t Ed_RefFunc(edRefWalk_t *w, wtgFunc_t *f) {
    uint32_t hits = w->mode == REF_FIND && f->name && !strcmp(f->name, w->name);
    FOR_EACH_ARRAY(wtgParam_t, p, f->params) hits += Ed_RefParam(w, p);
    if (w->mode == REF_DISABLE && hits && f->kind != WTG_CALL && f->enabled) f->enabled = 0, w->off++;
    FOR_EACH_ARRAY(wtgFunc_t, s, f->subs) hits += Ed_RefFunc(w, s);
    return hits;
}

/* A text's bytes before its closing NUL. */
static uint32_t Ed_RefLen(uint8_t const *text, uint32_t count) { return text ? (uint32_t)strnlen((char const *)text, count) : 0; }

void Ed_TrigFuncPlace(wtgTrigger_t const *g, uint32_t func, char *out, size_t size) {
    static edRefsString_t const kinds[WTG_KINDS] = { RS_EVENT, RS_CONDITION, RS_ACTION, RS_ACTION };
    uint32_t n = 0;
    FOR_LOOP(i, func + 1) n += g->funcs[i].kind == g->funcs[func].kind;
    Ed_RefsRead();
    snprintf(out, size, "%s %u", edr.text[kinds[MIN(g->funcs[func].kind, WTG_KINDS - 1u)]], n);
}

/* One place into out[*count] while there is room; *count counts every place. */
static void Ed_RefAdd(edTrigRef_t *out, uint32_t max, uint32_t *count, edTrigRef_t const *ref) {
    if (out && *count < max) out[*count] = *ref;
    ++*count;
}

/* The uses in a text, one place per line holding the name. */
static void Ed_RefText(edRefWalk_t *w, int32_t trig, uint8_t const *text, uint32_t count, edTrigRef_t *out, uint32_t max, uint32_t *n) {
    char const *s = (char const *)text;
    uint32_t const len = Ed_RefLen(text, count);
    uint32_t line = 1;
    for (uint32_t at = 0; at < len; line++) {
        char const *nl = memchr(s + at, '\n', len - at);
        uint32_t const end = nl ? (uint32_t)(nl - s) : len;
        uint32_t const hits = Ed_RefWords(s + at, end - at, w->jass) + (w->id[0] ? Ed_RefWords(s + at, end - at, w->id) : 0);
        if (hits) {
            edTrigRef_t ref = { .trig = trig, .func = -1, .line = line, .hits = hits };
            uint32_t const lead = (uint32_t)strspn(s + at, " \t");
            uint32_t const shown = MIN(end - at - MIN(lead, end - at), (uint32_t)ED_REFS_LINE);
            Ed_RefsRead();
            snprintf(ref.row, sizeof(ref.row), edr.text[RS_LINE], line);
            size_t const k = strlen(ref.row);
            snprintf(ref.row + k, sizeof(ref.row) - k, ": %.*s", (int)shown, s + at + MIN(lead, end - at));
            w->hits += hits, Ed_RefAdd(out, max, n, &ref);
        }
        at = end + 1;
    }
}

uint32_t Ed_TrigRefsCollect(cstring_t name, edTrigRef_t *out, uint32_t max) {
    edRefWalk_t w;
    uint32_t n = 0;
    if (!name || !*name || !Ed_TrigEnsure()) return 0;
    Ed_RefSetup(&w, name);
    if (edt.t.wct) Ed_RefText(&w, ED_TRIG_ROOT, edt.t.code, ARRAY_COUNT(edt.t.code), out, max, &n);
    FOR_LOOP(t, ARRAY_COUNT(edt.t.triggers)) {
        wtgTrigger_t *g = &edt.t.triggers[t];
        if (g->custom) Ed_RefText(&w, (int32_t)t, g->text, ARRAY_COUNT(g->text), out, max, &n);
        FOR_LOOP(i, g->custom ? 0 : ARRAY_COUNT(g->funcs)) {
            uint32_t const hits = Ed_RefFunc(&w, &g->funcs[i]);
            if (!hits) continue;
            edTrigRef_t ref = { .trig = (int32_t)t, .func = (int32_t)i, .hits = hits };
            char words[ED_REFS_ROW - 2]; /* what the row holds after ": ", so the cut is here, not a truncated print */
            Ed_TrigFuncPlace(g, i, ref.row, sizeof(ref.row)), Ed_TrigFuncText(&g->funcs[i], words, sizeof(words));
            size_t const k = strlen(ref.row);
            snprintf(ref.row + k, sizeof(ref.row) - k, ": %s", words);
            w.hits += hits, Ed_RefAdd(out, max, &n, &ref);
        }
    }
    if (out) edr.hits = w.hits;
    return n;
}

/* The len bytes at s with every whole-word from as to, a new NUL-closed string of *outlen bytes; NULL when from is
 * not there or memory ran out (said). */
static char *Ed_RefReplace(char const *s, uint32_t len, cstring_t from, cstring_t to, uint32_t *outlen) {
    uint32_t const hits = s ? Ed_RefWords(s, len, from) : 0;
    size_t const fl = strlen(from), tl = strlen(to);
    char *out = hits ? malloc(len + hits * tl + 1) : NULL;
    uint32_t o = 0;
    if (!hits) return NULL;
    if (!out) return fprintf(stderr, "editor: out of memory renaming %s in a trigger's text\n", from), NULL;
    for (uint32_t i = 0; i < len;) {
        bool const word = i + fl <= len && !memcmp(s + i, from, fl) && (!i || !Ed_RefIdent(s[i - 1])) &&
                          (i + fl == len || !Ed_RefIdent(s[i + fl]));
        if (word) memcpy(out + o, to, tl), o += (uint32_t)tl, i += (uint32_t)fl;
        else out[o++] = s[i++];
    }
    out[o] = '\0', *outlen = o;
    return out;
}

/* A text with every whole-word from as to, into *text (a NUL closing it, as war3map.wct holds it); the uses changed. */
static uint32_t Ed_RefRewrite(uint8_t **text, uint32_t *count, cstring_t from, cstring_t to) {
    uint32_t const len = Ed_RefLen(*text, *count), hits = *text ? Ed_RefWords((char const *)*text, len, from) : 0;
    uint32_t o = 0;
    char *out = Ed_RefReplace((char const *)*text, len, from, to, &o);
    if (!out) return 0;
    free(*text), *text = (uint8_t *)out, *count = o + 1;
    return hits;
}

uint32_t Ed_TrigRefsRename(cstring_t from, cstring_t to) {
    edRefWalk_t w = { .mode = REF_RENAME };
    uint32_t hits = 0;
    if (!from || !to || !strcmp(from, to) || !edt.have) return 0;
    /* a cut name would rewrite the uses to another variable's */
    if (strlen(from) >= sizeof(w.name) || strlen(to) + 4 >= sizeof(w.tojass))
        return fprintf(stderr, "editor: %s or %s is too long a name to rename its uses; they keep the old\n", from, to), 0;
    snprintf(w.name, sizeof(w.name), "%s", from), snprintf(w.to, sizeof(w.to), "%s", to);
    snprintf(w.jass, sizeof(w.jass), "udg_%.*s", (int)sizeof(w.jass) - 5, from);
    snprintf(w.tojass, sizeof(w.tojass), "udg_%.*s", (int)sizeof(w.tojass) - 5, to);
    FOR_EACH_ARRAY(wtgTrigger_t, g, edt.t.triggers) {
        FOR_EACH_ARRAY(wtgFunc_t, f, g->funcs) hits += Ed_RefFunc(&w, f);
        if (g->custom) hits += Ed_RefRewrite(&g->text, &ARRAY_COUNT(g->text), w.jass, w.tojass);
    }
    if (edt.t.wct) hits += Ed_RefRewrite(&edt.t.code, &ARRAY_COUNT(edt.t.code), w.jass, w.tojass);
    return hits;
}

uint32_t Ed_TrigRefsDisable(cstring_t var) {
    edRefWalk_t w = { .mode = REF_DISABLE };
    if (!var || !*var || !edt.have) return 0;
    snprintf(w.name, sizeof(w.name), "%s", var);
    snprintf(w.jass, sizeof(w.jass), "udg_%.*s", (int)sizeof(w.jass) - 5, var);
    FOR_EACH_ARRAY(wtgTrigger_t, g, edt.t.triggers) FOR_EACH_ARRAY(wtgFunc_t, f, g->funcs) Ed_RefFunc(&w, f);
    return w.off;
}

static int Ed_RefCmpVar(void const *a, void const *b) {
    return strcmp(edt.t.vars[*(uint32_t const *)a].name, edt.t.vars[*(uint32_t const *)b].name);
}

/* Variable index of name in the sorted order, -1 for none. */
static int32_t Ed_RefFindVar(uint32_t const *order, uint32_t n, char const *name, size_t len) {
    uint32_t lo = 0, hi = n;
    while (lo < hi) {
        uint32_t const mid = (lo + hi) / 2;
        cstring_t const v = edt.t.vars[order[mid]].name;
        int const c = strncmp(v, name, len) ? strncmp(v, name, len) : (v[len] ? 1 : 0);
        if (!c) return (int32_t)order[mid];
        if (c < 0) lo = mid + 1;
        else hi = mid;
    }
    return -1;
}

static void Ed_RefCountParam(uint32_t const *order, wtgParam_t const *p);
static void Ed_RefCountText(uint32_t const *order, uint8_t const *text, uint32_t count);
static void Ed_RefCountFunc(uint32_t const *order, wtgFunc_t const *f) {
    FOR_EACH_ARRAY(wtgParam_t, p, f->params) Ed_RefCountParam(order, p);
    FOR_EACH_ARRAY(wtgFunc_t, s, f->subs) Ed_RefCountFunc(order, s);
}

static void Ed_RefCountParam(uint32_t const *order, wtgParam_t const *p) {
    int32_t const v = p->type == WTG_VARIABLE && p->value ? Ed_RefFindVar(order, ARRAY_COUNT(edt.t.vars), p->value, strlen(p->value)) : -1;
    if (v >= 0) edr.uses[v]++;
    if (p->type == WTG_STRING && p->value) Ed_RefCountText(order, (uint8_t const *)p->value, (uint32_t)strlen(p->value)); /* Custom Script */
    if (p->call) Ed_RefCountFunc(order, p->call);
    if (p->index) Ed_RefCountParam(order, p->index);
}

/* Each udg_<name> word of a text counted for its variable. */
static void Ed_RefCountText(uint32_t const *order, uint8_t const *text, uint32_t count) {
    char const *s = (char const *)text;
    uint32_t const len = Ed_RefLen(text, count);
    for (uint32_t i = 0; i + 4 < len; i++) {
        if (memcmp(s + i, "udg_", 4) || (i && Ed_RefIdent(s[i - 1]))) continue;
        uint32_t e = i + 4;
        while (e < len && Ed_RefIdent(s[e])) e++;
        int32_t const v = Ed_RefFindVar(order, ARRAY_COUNT(edt.t.vars), s + i + 4, e - i - 4);
        if (v >= 0) edr.uses[v]++;
        i = e;
    }
}

/* Every variable's uses in one walk, the names found by binary search: a walk per variable was 380 walks of
 * BlizzardTD's 616 triggers each frame the dialog stood. */
static void Ed_RefCountAll(void) {
    uint32_t const n = ARRAY_COUNT(edt.t.vars);
    uint32_t *order = malloc(MAX(n, 1u) * sizeof(*order)), *uses = realloc(edr.uses, MAX(n, 1u) * sizeof(*uses));
    if (!order || !uses) return free(order), (void)fprintf(stderr, "editor: out of memory counting %u variables' uses\n", n);
    edr.uses = uses, ARRAY_COUNT(edr.uses) = n;
    memset(edr.uses, 0, n * sizeof(*edr.uses));
    FOR_LOOP(i, n) order[i] = i;
    bool named = true;
    FOR_LOOP(i, n) named &= edt.t.vars[i].name != NULL;
    if (named) {
        qsort(order, n, sizeof(*order), Ed_RefCmpVar);
        FOR_EACH_ARRAY(wtgTrigger_t, g, edt.t.triggers) {
            FOR_EACH_ARRAY(wtgFunc_t, f, g->funcs) Ed_RefCountFunc(order, f);
            if (g->custom) Ed_RefCountText(order, g->text, ARRAY_COUNT(g->text));
        }
        if (edt.t.wct) Ed_RefCountText(order, edt.t.code, ARRAY_COUNT(edt.t.code));
    }
    free(order);
    edr.ugen = edt.gen, edr.uedits = edt.edits, edr.uvars = n;
}

uint32_t Ed_TrigVarUses(uint32_t var) {
    if (!edt.have) return 0;
    if (edr.ugen != edt.gen || edr.uedits != edt.edits || edr.uvars != ARRAY_COUNT(edt.t.vars)) Ed_RefCountAll();
    return var < ARRAY_COUNT(edr.uses) ? edr.uses[var] : 0;
}

bool Ed_TrigGoto(int32_t sel, int32_t func) {
    if (!Ed_TrigShown()) Ed_CmdScripts();
    if (!Ed_TrigShown()) return false;
    /* a Console row outlives the triggers it was logged for: a place the map no longer has opens nothing */
    if (sel != ED_TRIG_ROOT && (sel < 0 || (uint32_t)sel >= ARRAY_COUNT(edt.t.triggers))) return false;
    Ed_TrigReveal(sel);
    Ed_TrigFuncsPick(func);
    return true;
}

/* The list again when the name or the triggers changed. */
static void Ed_RefsRefresh(void) {
    if (!strcmp(edr.shown, edr.query) && edr.gen == edt.gen && edr.edits == edt.edits) return;
    snprintf(edr.shown, sizeof(edr.shown), "%s", edr.query);
    edr.hits = 0, edr.count = Ed_TrigRefsCollect(edr.query, edr.refs, ED_REFS_MAX);
    edr.gen = edt.gen, edr.edits = edt.edits;
}

void Ed_TrigRefsFind(cstring_t name) {
    edpDock_t *dock = Ed_WorkspaceDock();
    /* a name longer than the field is cut, which finds another name's uses: said, not hidden */
    if (snprintf(edr.query, sizeof(edr.query), "%s", name ? name : "") >= (int)sizeof(edr.query))
        fprintf(stderr, "editor: References searches %s cut to %u bytes\n", name, (unsigned)sizeof(edr.query) - 1);
    Ed_RefsRefresh();
    Edp_DockSetOpen(dock, EDP_SLOT_BOTTOM, true), Edp_PanelActivate(dock, "wc3.references");
}

/* Typing in the tab's field: the viewport's letters and Delete are the field's (ed_script.c's Ed_ScriptTyping). */
bool Ed_TrigRefsTyping(void) {
    edpDock_t const *dock = Ed_WorkspaceDock();
    return edr.typing && dock->bottom_open && Edp_PanelIsActive(dock, "wc3.references");
}

/* One place: the trigger's name (the custom script code's label for the map's own code), then the use. */
static void Ed_RefsRow(edTrigRef_t const *r, float w) {
    struct nk_context *nk = ed.nk;
    cstring_t const where = r->trig == ED_TRIG_ROOT ? edr.text[RS_CODE] :
                            (uint32_t)r->trig < ARRAY_COUNT(edt.t.triggers) ? edt.t.triggers[r->trig].name : "";
    nk_layout_row(nk, NK_STATIC, (float)ed.lay[LAY_LABEL].height, 2, (float[]){ w * ED_REFS_PLACE, w * (1.0f - ED_REFS_PLACE) });
    /* both cells drawn, so a click on either opens the place: || would skip the second's drawing */
    bool const place = nk_select_label(nk, where, NK_TEXT_LEFT, nk_false);
    bool const use = nk_select_label(nk, r->row, NK_TEXT_LEFT, nk_false);
    if (place || use) Ed_TrigGoto(r->trig, r->func);
}

static void Ed_RefsPanelDraw(edpPanel_t *panel, struct nk_context *nk, struct nk_rect bounds) {
    char count[ED_MAX_STRING];
    (void)panel;
    Ed_RefsRead();
    edr.typing = false;
    if (nk_begin(nk, "ed_refs_panel", bounds, NK_WINDOW_NO_SCROLLBAR | Ed_BarFlags())) {
        struct nk_window const *win = nk->current;
        nk_hash const seq = win->edit.seq;
        Edp_SearchBox(nk, edr.query, sizeof(edr.query), edr.text[RS_HINT]);
        edr.typing = win->edit.active && win->edit.name == seq;
        Ed_RefsRefresh();
        snprintf(count, sizeof(count), edr.text[edr.count ? RS_COUNT : RS_NONE], edr.hits, edr.count);
        nk_layout_row_dynamic(nk, (float)ed.lay[LAY_LABEL].height, 1);
        nk_label_colored(nk, edr.query[0] ? count : "", NK_TEXT_LEFT, Edp_Theme()->text_muted);
        float const used = nk_widget_bounds(nk).y - bounds.y;
        nk_layout_row_dynamic(nk, MAX(40.0f, bounds.h - used - 8.0f), 1);
        if (nk_group_begin(nk, "ed_refs_rows", NK_WINDOW_BORDER)) {
            float const w = nk_window_get_content_region(nk).w;
            FOR_LOOP(i, MIN(edr.count, (uint32_t)ED_REFS_MAX)) Ed_RefsRow(&edr.refs[i], w);
            nk_group_end(nk);
        }
    }
    nk_end(nk);
}

static bool Ed_RefsVisible(void *user) { (void)user; return ed.doc.open; }

void Ed_TrigRefsRegister(edpDock_t *dock) {
    Ed_RefsRead();
    edpPanel_t panel = { .id = "wc3.references", .slot = EDP_SLOT_BOTTOM, .order = 1, .open = true,
                         .visible = Ed_RefsVisible, .draw = Ed_RefsPanelDraw };
    snprintf(panel.title, sizeof(panel.title), "%.*s", (int)sizeof(panel.title) - 1, edr.text[RS_TITLE]);
    Edp_PanelRegister(dock, &panel);
}

/* The tree menu's Find References for the chosen trigger: its gg_trg_ global. */
bool Ed_TrigRefsMenuItem(wtgTrigger_t const *g) {
    char var[ED_REFS_JASS];
    Ed_RefsRead();
    nk_layout_row_dynamic(ed.nk, (float)ed.lay[LAY_LABEL].height, 1);
    if (!g || g->comment) Ed_Grey(true);
    bool const hit = nk_contextual_item_label(ed.nk, edr.text[RS_FIND], NK_TEXT_LEFT) && g && !g->comment;
    if (!g || g->comment) Ed_Grey(false);
    if (hit) W3_VarName("gg_trg_", g->name, var, sizeof(var)), Ed_TrigRefsFind(var);
    return hit;
}
