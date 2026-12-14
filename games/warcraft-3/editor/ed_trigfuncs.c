/*
 * ed_trigfuncs.c - authoring GUI Events, Conditions, and Actions in the Trigger Editor
 * (docs/editor/trigger-functions.md). Reads eligible functions, categories, parameter types, defaults and presets
 * directly from UI\TriggerData.txt and UI\TriggerStrings.txt, presents World Editor's toolbar buttons, selectable
 * rows, right-click function menu, and function/parameter editor dialog, and commits every change as an undoable
 * CMD_TRIGGERS edit.
 */
#include "ed_trigfuncs.h"
#include "ed_trigger_local.h"
#include "ed_trigsearch.h"
#include "ed_chrome.h"
#include "ed_escape.h"
#include "ed_fit.h"
#include "ed_object.h"
#include <stdlib.h>
#include <string.h>

#define ED_TF_MAX_FUNCS 1024 // max functions in one TriggerData section (retail TriggerActions has ~650)
#define ED_TF_MAX_CATS 64    // max categories from [TriggerCategories]
#define ED_TF_MAX_PARAMS 16  // max parameters on one GUI function
#define ED_TF_MAX_CHOICES 128 // max preset + variable choices shown in one parameter dropdown
#define ED_TF_VAL 256        // bytes; parameter value buffer
#define ED_TF_DLG_W 560.0f   // pixels; function editor dialog width: the picker's name and words side by side
#define ED_TF_DLG_H 500.0f   // pixels; function editor dialog height: the picker, then up to 8 parameter rows
#define ED_TF_PICK_H 240.0f  // pixels; the picker: its search field and about 9 rows of matches
#define ED_TF_PAD 10.0f      // pixels; inner dialog margin
#define ED_TF_ROW 22.0f      // pixels; row height inside the function dialog
#define ED_TF_COMBO_H 200.0f // pixels; dropdown height
#define ED_TF_TOOL 24.0f     // pixels; toolbar icon button side (matches Ed_TrigFrame)
#define ED_TF_MENU_W 168.0f  // pixels; function list right-click menu width

typedef enum {
    TF_EVENT, TF_COND, TF_ACTION, TF_CM_EVENT, TF_CM_COND, TF_CM_ACTION, TF_CM_ENABLE, TF_CM_DELETE, TF_STR_COUNT
} edTfStr_t;

typedef enum { TFI_EVENT, TFI_COND, TFI_ACTION, TFI_COUNT } edTfIcon_t;

/* A function the dialog offers: its key, category, words (its layout, the parameters by name) and its name in World
 * Editor's list, after its category's ("Unit - Create Units"). */
typedef struct {
    char key[96];
    char cat[64];
    char label[ED_MAX_STRING];
    char name[ED_MAX_STRING];
} edTfEntry_t;

/* A [TriggerCategories] row: its key, its name, and whether its functions' names stand without it (its third field
 * is 1: Comment, Custom Script, If / Then / Else, which World Editor lists without "General - "). */
typedef struct {
    char key[64];
    char label[ED_MAX_STRING];
    bool bare;
} edTfCat_t;

typedef struct {
    int32_t type; /* WTG_PRESET, WTG_VARIABLE, WTG_STRING */
    char ptype[64];
    char value[ED_TF_VAL];
} edTfParam_t;

typedef struct {
    int32_t type;
    char key[96];
    char label[ED_MAX_STRING];
} edTfChoice_t;

static cstring_t const ed_tf_keys[TF_STR_COUNT] = {
    [TF_EVENT] = "WESTRING_TOOLBAR_SE_EVENT",
    [TF_COND] = "WESTRING_TOOLBAR_SE_COND",
    [TF_ACTION] = "WESTRING_TOOLBAR_SE_ACTION",
    [TF_CM_EVENT] = "WESTRING_FUNCLIST_CM_NEWEVENT",
    [TF_CM_COND] = "WESTRING_FUNCLIST_CM_NEWCOND",
    [TF_CM_ACTION] = "WESTRING_FUNCLIST_CM_NEWACTION",
    [TF_CM_ENABLE] = "WESTRING_FUNCLIST_CM_ENABLEFUNC",
    [TF_CM_DELETE] = "WESTRING_FUNCLIST_CM_DELETE",
};

static cstring_t const ed_tf_art[TFI_COUNT] = {
    [TFI_EVENT] = "ToolBarIcon_SE_NewEvent",
    [TFI_COND] = "ToolBarIcon_SE_NewCondition",
    [TFI_ACTION] = "ToolBarIcon_SE_NewAction",
};

static cstring_t const ed_tf_word_sec[3] = {
    "TriggerEventStrings", "TriggerConditionStrings", "TriggerActionStrings",
};

static struct {
    char text[TF_STR_COUNT][ED_MAX_STRING];
    PATHSTR art[TFI_COUNT];
    uint32_t icons[TFI_COUNT];
    bool art_loaded;
    int32_t sel_func;   /* selected index in current trigger's g->funcs, or -1 */
    int32_t sel_trig;   /* edt.sel for which sel_func is valid */
    bool editing;       /* function picker/editor dialog is up */
    wtgKind_t kind;     /* WTG_EVENT, WTG_CONDITION, WTG_ACTION */
    int32_t edit_idx;   /* existing func index in g->funcs, or -1 for new */
    edTfCat_t cats[ED_TF_MAX_CATS];
    uint32_t num_cats;
    edTfEntry_t funcs[ED_TF_MAX_FUNCS];
    uint32_t num_funcs, func_idx;
    edTfParam_t params[ED_TF_MAX_PARAMS];
    uint32_t num_params;
    edTrigPickRow_t rows[ED_TF_MAX_FUNCS]; /* funcs as the picker lists them (ed_trigsearch.c) */
    bool reveal;                           /* sel_func was chosen from outside: the list scrolls to it */
} edtf = { .sel_func = -1, .sel_trig = -1, .edit_idx = -1 };

void Ed_TrigFuncsStrings(stbIniCache_t const *ini, stbIniCache_t const *art) {
    FOR_LOOP(s, TF_STR_COUNT) Ed_Resolve(ini, ed_tf_keys[s], edtf.text[s]);
    FOR_LOOP(i, TFI_COUNT) {
        cstring_t const p = art ? Stb_IniCacheFind(art, "WorldEditArt", ed_tf_art[i]) : NULL;
        if (art && !p) fprintf(stderr, "editor: UI\\WorldEditData.txt has no %s in [WorldEditArt]\n", ed_tf_art[i]);
        snprintf(edtf.art[i], sizeof(edtf.art[i]), "%s", p ? p : "");
        edtf.icons[i] = 0;
    }
    edtf.art_loaded = false;
}

void Ed_TrigFuncsReset(void) {
    edtf.sel_func = edtf.sel_trig = edtf.edit_idx = -1, edtf.editing = false;
    edtf.num_cats = edtf.num_funcs = edtf.num_params = 0;
}

bool Ed_TrigFuncsOpen(void) { return edtf.editing; }

/* Extract the first quoted phrase of a TriggerStrings entry as a function's readable name. */
static void Ed_TfFuncLabel(wtgKind_t kind, cstring_t name, char *out, size_t size) {
    cstring_t const raw = kind < 3 ? Stb_IniCacheFind(&edt.words, ed_tf_word_sec[kind], name) : NULL;
    if (!raw || !*raw) { snprintf(out, size, "%s", name); return; }
    size_t n = 0;
    for (cstring_t p = raw; *p && n + 1 < size;) {
        if (*p == '"') {
            p++;
            while (*p && *p != '"' && n + 1 < size) out[n++] = *p++;
            if (*p == '"') p++;
        } else if (*p == '~') {
            p++;
            while (*p && *p != ',' && n + 1 < size) out[n++] = *p++;
        } else p++;
    }
    out[n] = '\0';
    if (!out[0]) snprintf(out, size, "%s", name);
}

static void Ed_TfFreeParam(wtgParam_t *p);
static void Ed_TfFreeFunc(wtgFunc_t *f) {
    if (!f) return;
    free(f->name);
    FOR_EACH_ARRAY(wtgParam_t, p, f->params) Ed_TfFreeParam(p);
    free(f->params);
    FOR_EACH_ARRAY(wtgFunc_t, s, f->subs) Ed_TfFreeFunc(s);
    free(f->subs);
    *f = (wtgFunc_t){ 0 };
}

static void Ed_TfFreeParam(wtgParam_t *p) {
    if (!p) return;
    free(p->value);
    if (p->call) Ed_TfFreeFunc(p->call), free(p->call);
    if (p->index) Ed_TfFreeParam(p->index), free(p->index);
    *p = (wtgParam_t){ 0 };
}

/* Populate edtf.params for the currently selected function from _<Name>_Defaults or an existing wtgFunc_t. */
static void Ed_TfInitParams(wtgFunc_t const *existing) {
    edtf.num_params = 0;
    if (edtf.func_idx >= edtf.num_funcs) return;
    cstring_t const fname = edtf.funcs[edtf.func_idx].key;
    cstring_t const sec = W3_TriggerSection(edtf.kind);
    cstring_t const line = Stb_IniCacheFind(&edt.data, sec, fname);
    char def_key[128];
    snprintf(def_key, sizeof(def_key), "_%s_Defaults", fname);
    cstring_t const defs = Stb_IniCacheFind(&edt.data, sec, def_key);
    int32_t const argc = W3_TriggerArgc(&edt.data, edtf.kind, fname);
    if (argc <= 0) return;
    uint32_t const n = MIN((uint32_t)argc, (uint32_t)ED_TF_MAX_PARAMS);
    uint32_t const ver = edt.t.version >= WTG_TFT ? 1u : 0u;
    edtf.num_params = n;
    FOR_LOOP(i, n) {
        edTfParam_t *pm = &edtf.params[i];
        memset(pm, 0, sizeof(*pm));
        W3_DataField(line, 1u + i, pm->ptype, sizeof(pm->ptype));
        if (existing && i < ARRAY_COUNT(existing->params)) {
            pm->type = existing->params[i].type == WTG_UNSET ? WTG_STRING : existing->params[i].type;
            snprintf(pm->value, sizeof(pm->value), "%s", existing->params[i].value ? existing->params[i].value : "");
            continue;
        }
        char def[ED_TF_VAL] = "";
        bool const has_def = W3_DataField(defs, i, def, sizeof(def)) && strcmp(def, "_");
        if (has_def && Stb_IniCacheFind(&edt.data, "TriggerParams", def)) {
            pm->type = WTG_PRESET, snprintf(pm->value, sizeof(pm->value), "%s", def);
            continue;
        }
        if (has_def) {
            pm->type = WTG_STRING, snprintf(pm->value, sizeof(pm->value), "%s", def);
            continue;
        }
        /* Pick first matching [TriggerParams] preset if any, else a sensible literal default. */
        stbIniPair_t *pairs = NULL;
        uint32_t const np = Stb_IniCacheKeys(&edt.data, "TriggerParams", &pairs);
        bool picked = false;
        FOR_LOOP(k, np) {
            char pv[16] = "", pt[64] = "";
            if (!W3_DataField(pairs[k].value, 0, pv, sizeof(pv)) || !W3_DataField(pairs[k].value, 1, pt, sizeof(pt))) continue;
            if ((uint32_t)atoi(pv) <= ver && !strcmp(pt, pm->ptype)) {
                pm->type = WTG_PRESET, snprintf(pm->value, sizeof(pm->value), "%s", pairs[k].key), picked = true;
                break;
            }
        }
        free(pairs);
        if (picked) continue;
        pm->type = WTG_STRING;
        if (!strcmp(pm->ptype, "real")) snprintf(pm->value, sizeof(pm->value), "1.00");
        else if (!strcmp(pm->ptype, "integer")) snprintf(pm->value, sizeof(pm->value), "0");
    }
}

/* Each function's name in World Editor's list: the first of its two lines in UI\TriggerStrings.txt (the second is its
 * words), after its category's name unless the category stands bare; its key where the file has no line for it. */
static void Ed_TfNames(void) {
    stbIniPair_t *pairs = NULL;
    uint32_t const n = edtf.kind < 3 ? Stb_IniCacheKeys(&edt.words, ed_tf_word_sec[edtf.kind], &pairs) : 0;
    FOR_LOOP(f, edtf.num_funcs) {
        edTfEntry_t *e = &edtf.funcs[f];
        cstring_t name = e->key, cat = "";
        FOR_LOOP(k, n) if (!strcmp(pairs[k].key, e->key)) {
            name = pairs[k].value;
            break;
        }
        FOR_LOOP(c, edtf.num_cats) if (e->cat[0] && !edtf.cats[c].bare && !strcmp(edtf.cats[c].key, e->cat)) cat = edtf.cats[c].label;
        int const len = *name == '"' ? (int)strcspn(name + 1, "\"") : (int)strlen(name);
        if (snprintf(e->name, sizeof(e->name), "%s%s%.*s", cat, *cat ? " - " : "", len, name + (*name == '"')) >= (int)sizeof(e->name))
            fprintf(stderr, "editor: %s's name in the function list is cut to %u bytes\n", e->key, (unsigned)sizeof(e->name) - 1);
        edtf.rows[f] = (edTrigPickRow_t){ e->name, e->label, e->key };
    }
    free(pairs);
}

/* Load categories and eligible functions for edtf.kind from UI\TriggerData.txt. */
static void Ed_TfLoadCatalog(wtgFunc_t const *existing) {
    uint32_t const ver = edt.t.version >= WTG_TFT ? 1u : 0u;
    cstring_t const sec = W3_TriggerSection(edtf.kind);
    stbIniPair_t *pairs = NULL;
    edtf.num_cats = 0;
    uint32_t const nc = Stb_IniCacheKeys(&edt.data, "TriggerCategories", &pairs);
    FOR_LOOP(i, nc) {
        char wk[ED_MAX_STRING] = "", bare[4] = "";
        if (edtf.num_cats >= ED_TF_MAX_CATS) break;
        edTfCat_t *c = &edtf.cats[edtf.num_cats++];
        snprintf(c->key, sizeof(c->key), "%s", pairs[i].key);
        if (W3_DataField(pairs[i].value, 0, wk, sizeof(wk))) Ed_Resolve(Ed_Strings(), wk, c->label);
        else snprintf(c->label, sizeof(c->label), "%s", pairs[i].key);
        c->bare = W3_DataField(pairs[i].value, 2, bare, sizeof(bare)) && !strcmp(bare, "1");
    }
    free(pairs), pairs = NULL;
    uint32_t const nf = Stb_IniCacheKeys(&edt.data, sec, &pairs);
    edtf.num_funcs = 0, edtf.func_idx = 0;
    FOR_LOOP(i, nf) {
        char f0[16] = "", ckey[128];
        if (edtf.num_funcs >= ED_TF_MAX_FUNCS || pairs[i].key[0] == '_') continue;
        if (!W3_DataField(pairs[i].value, 0, f0, sizeof(f0)) || (uint32_t)atoi(f0) > ver) continue;
        edTfEntry_t *e = &edtf.funcs[edtf.num_funcs];
        snprintf(e->key, sizeof(e->key), "%s", pairs[i].key);
        snprintf(ckey, sizeof(ckey), "_%s_Category", pairs[i].key);
        cstring_t const cat = Stb_IniCacheFind(&edt.data, sec, ckey);
        snprintf(e->cat, sizeof(e->cat), "%s", cat ? cat : "");
        Ed_TfFuncLabel(edtf.kind, pairs[i].key, e->label, sizeof(e->label));
        if (existing && existing->name && !strcmp(existing->name, e->key)) edtf.func_idx = edtf.num_funcs;
        edtf.num_funcs++;
    }
    free(pairs);
    Ed_TfNames();
    Ed_TfInitParams(existing);
}

static void Ed_TfOpen(wtgKind_t kind, int32_t edit_idx) {
    wtgTrigger_t const *g = Ed_TrigSel();
    if (!g || g->comment || g->custom) return;
    wtgFunc_t const *ex = edit_idx >= 0 && (uint32_t)edit_idx < ARRAY_COUNT(g->funcs) ? &g->funcs[edit_idx] : NULL;
    edtf.kind = ex ? (wtgKind_t)ex->kind : kind;
    edtf.edit_idx = ex ? edit_idx : -1;
    edtf.editing = true, ed.dialog = DLG_TRIGGER;
    Ed_TfLoadCatalog(ex);
    Ed_TrigPickOpen(ex ? (int32_t)edtf.func_idx : -1);
}

void Ed_TrigFuncsPick(int32_t func) { edtf.sel_func = func, edtf.sel_trig = edt.sel, edtf.reveal = func >= 0; }

int32_t Ed_TrigFuncsReveal(void) {
    int32_t const f = edtf.reveal && edtf.sel_trig == edt.sel ? edtf.sel_func : -1;
    return edtf.reveal = false, f;
}

static void Ed_TfDelete(wtgTrigger_t *g, int32_t idx) {
    if (!g || idx < 0 || (uint32_t)idx >= ARRAY_COUNT(g->funcs)) return;
    Ed_TfFreeFunc(&g->funcs[idx]);
    uint32_t const last = --ARRAY_COUNT(g->funcs);
    memmove(&g->funcs[idx], &g->funcs[idx + 1], (last - (uint32_t)idx) * sizeof(*g->funcs));
    if (edtf.sel_func >= (int32_t)last) edtf.sel_func = (int32_t)last - 1;
    Ed_TrigCommit(TS_UNDO_MODIFY_TRIGGER, false);
}

static void Ed_TfToggleEnable(wtgTrigger_t *g, int32_t idx) {
    if (!g || idx < 0 || (uint32_t)idx >= ARRAY_COUNT(g->funcs)) return;
    g->funcs[idx].enabled = !g->funcs[idx].enabled;
    Ed_TrigCommit(TS_UNDO_MODIFY_TRIGGER, false);
}

/* Commit the dialog's chosen function and parameters into the selected trigger as one undoable edit. */
static bool Ed_TfCommit(void) {
    wtgTrigger_t *g = Ed_TrigSel();
    if (!g || g->comment || g->custom || edtf.func_idx >= edtf.num_funcs) return false;
    char *fn = strdup(edtf.funcs[edtf.func_idx].key);
    wtgParam_t *ps = edtf.num_params ? calloc(edtf.num_params, sizeof(*ps)) : NULL;
    if (!fn || (edtf.num_params && !ps)) return free(fn), free(ps), false;
    FOR_LOOP(i, edtf.num_params) {
        ps[i] = (wtgParam_t){ .type = edtf.params[i].type, .value = strdup(edtf.params[i].value) };
        if (!ps[i].value) {
            FOR_LOOP(k, i) free(ps[k].value);
            return free(ps), free(fn), false;
        }
    }
    if (edtf.edit_idx < 0 || (uint32_t)edtf.edit_idx >= ARRAY_COUNT(g->funcs)) {
        /* after the chosen row of the same kind, as UE5's graph and a text editor insert: appended, a new action of a
         * long trigger landed at its end, far from the row the user worked at. Another kind's row lists apart, so
         * the new function goes last among its own then, as before. */
        bool const after = edtf.sel_trig == edt.sel && edtf.sel_func >= 0 && (uint32_t)edtf.sel_func < ARRAY_COUNT(g->funcs) &&
                           g->funcs[edtf.sel_func].kind == edtf.kind;
        uint32_t const at = after ? (uint32_t)edtf.sel_func + 1 : ARRAY_COUNT(g->funcs);
        wtgFunc_t *grown = realloc(g->funcs, (ARRAY_COUNT(g->funcs) + 1) * sizeof(*grown));
        if (!grown) {
            FOR_LOOP(i, edtf.num_params) free(ps[i].value);
            return free(ps), free(fn), false;
        }
        memmove(grown + at + 1, grown + at, (ARRAY_COUNT(g->funcs) - at) * sizeof(*grown));
        g->funcs = grown, ARRAY_COUNT(g->funcs)++;
        g->funcs[at] = (wtgFunc_t){ .kind = edtf.kind, .name = fn, .enabled = 1, .params = ps, .params_count = edtf.num_params };
        edtf.sel_func = (int32_t)at, edtf.sel_trig = edt.sel;
    } else {
        /* The dialog shows a parameter as its type and value only: one left as it was keeps what it cannot show (a
         * nested call, an array index), and the same function keeps the functions nested in it (an If's branches, a
         * loop's actions). Before, OK rebuilt the function from the shown values: "Set A[M] = (Units in R)" became
         * "Set A = GetUnitsInRectAll" and an If lost its body. */
        wtgFunc_t *f = &g->funcs[edtf.edit_idx];
        uint32_t const en = f->enabled, grp = f->group;
        bool const same = f->name && !strcmp(f->name, fn);
        FOR_LOOP(i, same ? MIN(edtf.num_params, ARRAY_COUNT(f->params)) : 0) {
            wtgParam_t *old = &f->params[i];
            int32_t const shown = old->type == WTG_UNSET ? WTG_STRING : old->type; /* as Ed_TfInitParams shows it */
            if (shown != ps[i].type || strcmp(old->value ? old->value : "", ps[i].value)) continue;
            Ed_TfFreeParam(&ps[i]), ps[i] = *old, *old = (wtgParam_t){ 0 };
        }
        wtgFunc_t *subs = same ? f->subs : NULL;
        uint32_t const nsubs = same ? ARRAY_COUNT(f->subs) : 0;
        if (same) f->subs = NULL, ARRAY_COUNT(f->subs) = 0;
        Ed_TfFreeFunc(f);
        *f = (wtgFunc_t){ .kind = edtf.kind, .group = grp, .name = fn, .enabled = en, .params = ps,
                          .params_count = edtf.num_params, .subs = subs, .subs_count = nsubs };
    }
    return Ed_TrigCommit(TS_UNDO_MODIFY_TRIGGER, false);
}

/* Collect matching [TriggerParams] presets and matching global variables for one parameter slot. */
static uint32_t Ed_TfChoices(cstring_t ptype, edTfChoice_t *out, uint32_t max) {
    uint32_t const ver = edt.t.version >= WTG_TFT ? 1u : 0u;
    uint32_t count = 0;
    stbIniPair_t *pairs = NULL;
    uint32_t const np = Stb_IniCacheKeys(&edt.data, "TriggerParams", &pairs);
    FOR_LOOP(k, np) {
        char pv[16] = "", pt[64] = "", pk[ED_MAX_STRING] = "";
        if (count >= max) break;
        if (!W3_DataField(pairs[k].value, 0, pv, sizeof(pv)) || !W3_DataField(pairs[k].value, 1, pt, sizeof(pt))) continue;
        if ((uint32_t)atoi(pv) > ver || strcmp(pt, ptype)) continue;
        edTfChoice_t *c = &out[count++];
        c->type = WTG_PRESET, snprintf(c->key, sizeof(c->key), "%s", pairs[k].key);
        if (W3_DataField(pairs[k].value, 3, pk, sizeof(pk))) Ed_Resolve(Ed_Strings(), pk, c->label);
        else snprintf(c->label, sizeof(c->label), "%s", pairs[k].key);
    }
    free(pairs);
    FOR_EACH_ARRAY(wtgVar_t, v, edt.t.vars) {
        if (count >= max || v->array || !v->type || strcmp(v->type, ptype)) continue;
        edTfChoice_t *c = &out[count++];
        c->type = WTG_VARIABLE, snprintf(c->key, sizeof(c->key), "%s", v->name);
        snprintf(c->label, sizeof(c->label), "udg_%s", v->name);
    }
    return count;
}

static bool Ed_TfToolBtn(edTfIcon_t icon, edTfStr_t tip, bool can) {
    struct nk_context *nk = ed.nk;
    struct nk_rect const b = nk_widget_bounds(nk);
    if (!can) Ed_Grey(true);
    bool const hit = edtf.icons[icon] ? nk_button_image(nk, nk_image_id((int)edtf.icons[icon])) : nk_button_label(nk, edtf.text[tip]);
    if (!can) Ed_Grey(false);
    if (nk_input_is_mouse_hovering_rect(&nk->input, b)) Ed_Tooltip(edtf.text[tip]);
    return hit && can;
}

void Ed_TrigFuncsToolbar(bool can_edit) {
    if (!edtf.art_loaded) {
        FOR_LOOP(i, TFI_COUNT)
            edtf.icons[i] = edtf.art[i][0] ? Ed_ArtIcon(edtf.art[i]) : 0;
        edtf.art_loaded = true;
    }
    if (Ed_TfToolBtn(TFI_EVENT, TF_EVENT, can_edit)) Ed_TfOpen(WTG_EVENT, -1);
    if (Ed_TfToolBtn(TFI_COND, TF_COND, can_edit)) Ed_TfOpen(WTG_CONDITION, -1);
    if (Ed_TfToolBtn(TFI_ACTION, TF_ACTION, can_edit)) Ed_TfOpen(WTG_ACTION, -1);
}

void Ed_TrigFuncsRow(wtgTrigger_t *g, uint32_t idx, uint32_t depth, uint32_t icon, cstring_t text) {
    struct nk_context *nk = ed.nk;
    if (edtf.sel_trig != edt.sel) edtf.sel_func = -1, edtf.sel_trig = edt.sel;
    bool const chosen = edtf.sel_func == (int32_t)idx;
    nk_layout_row_begin(nk, NK_STATIC, (float)ed.lay[LAY_LABEL].height, 3);
    nk_layout_row_push(nk, (float)depth * 16.0f + 1), nk_spacing(nk, 1);
    nk_layout_row_push(nk, 16.0f);
    if (icon) nk_image(nk, nk_image_id((int)icon));
    else nk_spacing(nk, 1);
    nk_layout_row_push(nk, Ed_TextWidth(text) + 4 * nk->style.selectable.padding.x + 8);
    struct nk_rect const b = nk_widget_bounds(nk);
    bool const dbl = nk_input_is_mouse_click_in_rect(&nk->input, NK_BUTTON_DOUBLE, b);
    if (nk_input_is_mouse_click_in_rect(&nk->input, NK_BUTTON_RIGHT, b)) edtf.sel_func = (int32_t)idx;
    if (nk_select_label(nk, text, NK_TEXT_LEFT, chosen) != chosen) edtf.sel_func = (int32_t)idx;
    if (dbl && g) Ed_TfOpen((wtgKind_t)g->funcs[idx].kind, (int32_t)idx);
    nk_layout_row_end(nk);
}

static bool Ed_TfMenuItem(edTfStr_t text, bool can) {
    nk_layout_row_dynamic(ed.nk, (float)ed.lay[LAY_LABEL].height, 1);
    if (!can) Ed_Grey(true);
    bool const hit = nk_contextual_item_label(ed.nk, edtf.text[text], NK_TEXT_LEFT);
    if (!can) Ed_Grey(false);
    return hit && can;
}

void Ed_TrigFuncsMenu(wtgTrigger_t *g, struct nk_rect bounds) {
    if (!g || g->comment || g->custom) return;
    float const h = (float)ed.lay[LAY_LABEL].height + ed.nk->style.window.spacing.y;
    if (!nk_contextual_begin(ed.nk, 0, nk_vec2(ED_TF_MENU_W, 5 * h + 2 * ed.nk->style.window.padding.y), bounds)) return;
    Ed_EscapePopup();
    bool const has = edtf.sel_trig == edt.sel && edtf.sel_func >= 0 && (uint32_t)edtf.sel_func < ARRAY_COUNT(g->funcs);
    if (Ed_TfMenuItem(TF_CM_EVENT, true)) Ed_TfOpen(WTG_EVENT, -1);
    if (Ed_TfMenuItem(TF_CM_COND, true)) Ed_TfOpen(WTG_CONDITION, -1);
    if (Ed_TfMenuItem(TF_CM_ACTION, true)) Ed_TfOpen(WTG_ACTION, -1);
    if (Ed_TfMenuItem(TF_CM_ENABLE, has)) Ed_TfToggleEnable(g, edtf.sel_func);
    if (Ed_TfMenuItem(TF_CM_DELETE, has)) Ed_TfDelete(g, edtf.sel_func);
    nk_contextual_end(ed.nk);
}

/* Draw parameter rows inside Ed_TrigFuncsDialog. */
static void Ed_TfDrawParams(float x, float y, float w) {
    struct nk_context *nk = ed.nk;
    edTfChoice_t choices[ED_TF_MAX_CHOICES];
    FOR_LOOP(i, edtf.num_params) {
        edTfParam_t *pm = &edtf.params[i];
        char tlabel[ED_MAX_STRING];
        Ed_TrigTypeName(pm->ptype, tlabel);
        float const ry = y + (float)i * (ED_TF_ROW + 6.0f);
        uint32_t const nc = Ed_TfChoices(pm->ptype, choices, ED_TF_MAX_CHOICES);
        Ed_Put(x, ry, 110.0f, ED_TF_ROW);
        nk_label(nk, tlabel, NK_TEXT_LEFT);
        if (nc) {
            float const cw = pm->type == WTG_STRING ? (w - 116.0f) * 0.5f : (w - 116.0f);
            cstring_t cur = pm->value;
            FOR_LOOP(k, nc) if (choices[k].type == pm->type && !strcmp(choices[k].key, pm->value)) cur = choices[k].label;
            Ed_Put(x + 116.0f, ry, cw, ED_TF_ROW);
            if (nk_combo_begin_label(nk, cur, nk_vec2(cw, ED_TF_COMBO_H))) {
                Ed_EscapePopup();
                nk_layout_row_dynamic(nk, ED_TF_ROW, 1);
                FOR_LOOP(k, nc) if (nk_combo_item_label(nk, choices[k].label, NK_TEXT_LEFT))
                    pm->type = choices[k].type, snprintf(pm->value, sizeof(pm->value), "%s", choices[k].key);
                nk_combo_end(nk);
            }
            if (pm->type == WTG_STRING) {
                Ed_Put(x + 122.0f + cw, ry, w - 122.0f - cw, ED_TF_ROW);
                nk_edit_string_zero_terminated(nk, NK_EDIT_FIELD, pm->value, sizeof(pm->value), NULL);
            }
        } else {
            Ed_Put(x + 116.0f, ry, w - 116.0f, ED_TF_ROW);
            nk_edit_string_zero_terminated(nk, NK_EDIT_FIELD, pm->value, sizeof(pm->value), NULL);
        }
    }
}

void Ed_TrigFuncsDialog(void) {
    float const w = ED_TF_DLG_W, h = ED_TF_DLG_H, p = ED_TF_PAD, inner = w - 2 * p;
    cstring_t const title = edtf.text[edtf.kind == WTG_EVENT ? TF_EVENT : edtf.kind == WTG_CONDITION ? TF_COND : TF_ACTION];
    bool const shown = Ed_DialogBegin("trig_func", title, w, h);
    if (shown) {
        /* the searchable picker in place of World Editor's category drop-down and its drop-down of every function of
         * the category (some 650 actions in "All"), which showed a dozen rows at a time */
        int32_t const got = Ed_TrigPickDraw(edtf.rows, edtf.num_funcs, (int32_t)edtf.func_idx, nk_rect(p, p, inner, ED_TF_PICK_H));
        if (got >= 0 && (uint32_t)got != edtf.func_idx) edtf.func_idx = (uint32_t)got, Ed_TfInitParams(NULL);
        Ed_TfDrawParams(p, p + ED_TF_PICK_H + 8.0f, inner);
        int const hit = Ed_Buttons(w, h, (edString_t[]){ S_OK, S_CANCEL }, 2);
        if (hit == 0 && Ed_TfCommit()) edtf.editing = false, ed.dialog = DLG_NONE;
        else if (hit == 1) edtf.editing = false, ed.dialog = DLG_NONE;
    }
    Ed_DialogEnd(shown);
}
