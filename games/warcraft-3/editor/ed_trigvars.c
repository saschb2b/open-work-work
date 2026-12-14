/*
 * ed_trigvars.c - creating, editing and deleting Trigger Editor global variables (docs/editor/trigger-variables.md).
 * The list lives in [VariablesDialog] with World Editor's Add, Edit and Delete toolbar buttons; Add and Edit open
 * [VariableDialog] placed pixel-for-pixel from UI\WorldEditLayout.txt. Eligible global variable types come from
 * [TriggerTypes] of UI\TriggerData.txt (filtered by edition and global-variable flag, in file order). Every change
 * commits through Ed_TrigCommit (CMD_TRIGGERS) so Undo/Redo restores war3map.wtg and Save regenerates war3map.j.
 */
#include "ed_trigvars.h"
#include "ed_trigger_local.h"
#include "ed_trigrefs.h"
#include "ed_trigvaruse.h"
#include "ed_chrome.h"
#include "ed_escape.h"
#include "ed_fit.h"
#include "ed_object.h"
#include <ctype.h>
#include <stdlib.h>

#define ED_TV_TYPES 128      // max global variable types from [TriggerTypes]; retail 1.29.2 lists ~70
#define ED_TV_ARRAY_MAX 8192 // max JASS array size in Warcraft III (JASS_MAX_ARRAY_SIZE = 8192)
#define ED_TV_TOOL 24.0f     // pixels; Add/Edit/Delete toolbar button side in [VariablesDialog]
#define ED_TV_COMBO_H 180.0f // pixels; height of [VariableDialog]'s Type drop-down list
#define ED_TV_CHECK_W 76.0f  // pixels; width of [VariableDialog]'s Array checkbox (between ArrayCheck_Pos and SizeLabel)
#define ED_TV_CHECK_H 18.0f  // pixels; height of [VariableDialog]'s Array checkbox
#define ED_TV_NUM 16         // bytes; buffer for ArraySizeEdit text ("8192")
#define ED_TV_VAL 256        // bytes; buffer for initial value text
#define ED_TV_NAME 0.24f     // of the list's width: the Name column; a name is one short identifier
#define ED_TV_COL 0.33f      // of the list's width: each of Type and Value, a third as before the Uses count came
                             // ("Neuer Zeitgeber (Standard)" was cut at 0.30); Uses takes the rest

/* Strings specific to variable authoring (UI\WorldEditStrings.txt). */
typedef enum {
    TV_ADD, TV_EDIT, TV_DEL, TV_ARR_SIZE, TV_CLEAR, TV_BAD_NAME, TV_STR_COUNT
} edTvString_t;

/* Toolbar icons for [VariablesDialog] ([WorldEditArt] of UI\WorldEditData.txt). */
typedef enum { TVI_ADD, TVI_EDIT, TVI_DEL, TVI_COUNT } edTvIcon_t;

/* Decoded [VariableDialog] rectangles from UI\WorldEditLayout.txt via DDX schema. */
typedef struct {
    cstring_t name;
    int32_t dlg[2];
    int32_t name_lbl_p[2], name_lbl_s[2], name_ed_p[2], name_ed_s[2];
    int32_t type_lbl_p[2], type_lbl_s[2], type_mn_p[2], type_mn_s[2];
    int32_t arr_chk_p[2], arr_lbl_p[2], arr_lbl_s[2], arr_ed_p[2], arr_ed_s[2];
    int32_t val_lbl_p[2], val_lbl_s[2], val_btn_p[2], val_btn_s[2];
    int32_t clr_btn_p[2], clr_btn_s[2];
} edTvLay_t;

typedef struct {
    char key[64];
    char label[ED_MAX_STRING];
} edTvType_t;

static cstring_t const ed_tv_keys[TV_STR_COUNT] = {
    [TV_ADD] = "WESTRING_MENU_ADDVARIABLE",
    [TV_EDIT] = "WESTRING_MENU_EDITVARIABLE",
    [TV_DEL] = "WESTRING_MENU_DELETEVARIABLE",
    [TV_ARR_SIZE] = "WESTRING_ARRAYSIZE",
    [TV_CLEAR] = "WESTRING_CLEARVALUE",
    [TV_BAD_NAME] = "WESTRING_WARNING_VARIABLENAMEINVALID",
};

static cstring_t const ed_tv_art[TVI_COUNT] = {
    [TVI_ADD] = "ToolBarIcon_SE_AddVariable",
    [TVI_EDIT] = "ToolBarIcon_SE_EditVariable",
    [TVI_DEL] = "ToolBarIcon_SE_DeleteVariable",
};

static slkField_t const ed_tv_schema[] = {
    { "", offsetof(edTvLay_t, name), STB_SLK_STR },
    { "Dlg_Size", offsetof(edTvLay_t, dlg[0]), STB_SLK_INT, .list = 1 },
    { "Dlg_Size", offsetof(edTvLay_t, dlg[1]), STB_SLK_INT, .list = 2 },
    { "NameLabel_Pos", offsetof(edTvLay_t, name_lbl_p[0]), STB_SLK_INT, .list = 1 },
    { "NameLabel_Pos", offsetof(edTvLay_t, name_lbl_p[1]), STB_SLK_INT, .list = 2 },
    { "NameLabel_Size", offsetof(edTvLay_t, name_lbl_s[0]), STB_SLK_INT, .list = 1 },
    { "NameLabel_Size", offsetof(edTvLay_t, name_lbl_s[1]), STB_SLK_INT, .list = 2 },
    { "NameEdit_Pos", offsetof(edTvLay_t, name_ed_p[0]), STB_SLK_INT, .list = 1 },
    { "NameEdit_Pos", offsetof(edTvLay_t, name_ed_p[1]), STB_SLK_INT, .list = 2 },
    { "NameEdit_Size", offsetof(edTvLay_t, name_ed_s[0]), STB_SLK_INT, .list = 1 },
    { "NameEdit_Size", offsetof(edTvLay_t, name_ed_s[1]), STB_SLK_INT, .list = 2 },
    { "TypeLabel_Pos", offsetof(edTvLay_t, type_lbl_p[0]), STB_SLK_INT, .list = 1 },
    { "TypeLabel_Pos", offsetof(edTvLay_t, type_lbl_p[1]), STB_SLK_INT, .list = 2 },
    { "TypeLabel_Size", offsetof(edTvLay_t, type_lbl_s[0]), STB_SLK_INT, .list = 1 },
    { "TypeLabel_Size", offsetof(edTvLay_t, type_lbl_s[1]), STB_SLK_INT, .list = 2 },
    { "TypeMenu_Pos", offsetof(edTvLay_t, type_mn_p[0]), STB_SLK_INT, .list = 1 },
    { "TypeMenu_Pos", offsetof(edTvLay_t, type_mn_p[1]), STB_SLK_INT, .list = 2 },
    { "TypeMenu_Size", offsetof(edTvLay_t, type_mn_s[0]), STB_SLK_INT, .list = 1 },
    { "TypeMenu_Size", offsetof(edTvLay_t, type_mn_s[1]), STB_SLK_INT, .list = 2 },
    { "ArrayCheck_Pos", offsetof(edTvLay_t, arr_chk_p[0]), STB_SLK_INT, .list = 1 },
    { "ArrayCheck_Pos", offsetof(edTvLay_t, arr_chk_p[1]), STB_SLK_INT, .list = 2 },
    { "ArraySizeLabel_Pos", offsetof(edTvLay_t, arr_lbl_p[0]), STB_SLK_INT, .list = 1 },
    { "ArraySizeLabel_Pos", offsetof(edTvLay_t, arr_lbl_p[1]), STB_SLK_INT, .list = 2 },
    { "ArraySizeLabel_Size", offsetof(edTvLay_t, arr_lbl_s[0]), STB_SLK_INT, .list = 1 },
    { "ArraySizeLabel_Size", offsetof(edTvLay_t, arr_lbl_s[1]), STB_SLK_INT, .list = 2 },
    { "ArraySizeEdit_Pos", offsetof(edTvLay_t, arr_ed_p[0]), STB_SLK_INT, .list = 1 },
    { "ArraySizeEdit_Pos", offsetof(edTvLay_t, arr_ed_p[1]), STB_SLK_INT, .list = 2 },
    { "ArraySizeEdit_Size", offsetof(edTvLay_t, arr_ed_s[0]), STB_SLK_INT, .list = 1 },
    { "ArraySizeEdit_Size", offsetof(edTvLay_t, arr_ed_s[1]), STB_SLK_INT, .list = 2 },
    { "InitValLabel_Pos", offsetof(edTvLay_t, val_lbl_p[0]), STB_SLK_INT, .list = 1 },
    { "InitValLabel_Pos", offsetof(edTvLay_t, val_lbl_p[1]), STB_SLK_INT, .list = 2 },
    { "InitValLabel_Size", offsetof(edTvLay_t, val_lbl_s[0]), STB_SLK_INT, .list = 1 },
    { "InitValLabel_Size", offsetof(edTvLay_t, val_lbl_s[1]), STB_SLK_INT, .list = 2 },
    { "ValueButton_Pos", offsetof(edTvLay_t, val_btn_p[0]), STB_SLK_INT, .list = 1 },
    { "ValueButton_Pos", offsetof(edTvLay_t, val_btn_p[1]), STB_SLK_INT, .list = 2 },
    { "ValueButton_Size", offsetof(edTvLay_t, val_btn_s[0]), STB_SLK_INT, .list = 1 },
    { "ValueButton_Size", offsetof(edTvLay_t, val_btn_s[1]), STB_SLK_INT, .list = 2 },
    { "ClearButton_Pos", offsetof(edTvLay_t, clr_btn_p[0]), STB_SLK_INT, .list = 1 },
    { "ClearButton_Pos", offsetof(edTvLay_t, clr_btn_p[1]), STB_SLK_INT, .list = 2 },
    { "ClearButton_Size", offsetof(edTvLay_t, clr_btn_s[0]), STB_SLK_INT, .list = 1 },
    { "ClearButton_Size", offsetof(edTvLay_t, clr_btn_s[1]), STB_SLK_INT, .list = 2 },
    { NULL, 0, 0 },
};

static struct {
    char text[TV_STR_COUNT][ED_MAX_STRING];
    PATHSTR art[TVI_COUNT];
    uint32_t icons[TVI_COUNT];
    bool art_loaded;
    edTvLay_t lay;
    edTvType_t types[ED_TV_TYPES];
    uint32_t num_types;
    int32_t sel;       /* selected variable index in edt.t.vars, or -1 */
    bool reveal;       /* sel was chosen from outside: the list scrolls to it */
    bool editing;      /* [VariableDialog] sub-dialog is up */
    int32_t edit_idx;  /* index being edited, or -1 for a new variable */
    bool focus;
    char name[ED_MAX_STRING];
    uint32_t type_idx;
    nk_bool is_array;
    char size_text[ED_TV_NUM];
    char val_text[ED_TV_VAL];
} edtv = { .sel = -1, .edit_idx = -1 };

void Ed_TrigVarsStrings(stbIniCache_t const *ini, stbIniCache_t const *art) {
    FOR_LOOP(s, TV_STR_COUNT) Ed_Resolve(ini, ed_tv_keys[s], edtv.text[s]);
    FOR_LOOP(i, TVI_COUNT) {
        cstring_t const p = art ? Stb_IniCacheFind(art, "WorldEditArt", ed_tv_art[i]) : NULL;
        if (art && !p) fprintf(stderr, "editor: UI\\WorldEditData.txt has no %s in [WorldEditArt]\n", ed_tv_art[i]);
        snprintf(edtv.art[i], sizeof(edtv.art[i]), "%s", p ? p : "");
        edtv.icons[i] = 0;
    }
    edtv.art_loaded = false;
}

void Ed_TrigVarsLayout(stbIniCache_t const *ini) {
    edTvLay_t *rows = NULL;
    uint32_t const n = ini ? Stb_IniDecode(ini, ed_tv_schema, (void **)&rows, sizeof(*rows)) : 0;
    edtv.lay = (edTvLay_t){ 0 };
    FOR_LOOP(i, n) if (rows[i].name && !strcmp(rows[i].name, "VariableDialog")) edtv.lay = rows[i];
    edtv.lay.name = NULL;
    for (slkField_t const *f = ed_tv_schema + 1; ini && f->column; f++)
        if (f->list < 2 && !Stb_IniCacheFind(ini, "VariableDialog", f->column))
            fprintf(stderr, "editor: UI\\WorldEditLayout.txt has no %s in [VariableDialog]\n", f->column);
    FS_SLKFreeRows(ed_tv_schema, rows, n, sizeof(*rows));
}

void Ed_TrigVarsReset(void) { edtv.sel = edtv.edit_idx = -1, edtv.editing = false, edtv.num_types = 0, Ed_TvUseReset(); }

/* Ed_TvUseReset empties the filter, which could hide the variable, and ends a delete question left open. */
void Ed_TrigVarsChoose(uint32_t var) {
    if (var >= ARRAY_COUNT(edt.t.vars)) return (void)fprintf(stderr, "editor: no variable %u to choose\n", var);
    Ed_TrigAskVariables(), Ed_TvUseReset();
    edtv.sel = (int32_t)var, edtv.reveal = true, edtv.editing = false;
}

/* Populate eligible global variable types from [TriggerTypes] for the open map's wtg version. */
static void Ed_TvLoadTypes(void) {
    stbIniPair_t *pairs = NULL;
    uint32_t const n = Stb_IniCacheKeys(&edt.data, "TriggerTypes", &pairs);
    uint32_t const ver = edt.t.version >= WTG_TFT ? 1u : 0u;
    edtv.num_types = 0;
    FOR_LOOP(i, n) {
        char f0[16] = "", f1[16] = "";
        if (edtv.num_types >= ED_TV_TYPES) break;
        if (!W3_DataField(pairs[i].value, 0, f0, sizeof(f0)) || !W3_DataField(pairs[i].value, 1, f1, sizeof(f1))) continue;
        if ((uint32_t)atoi(f0) > ver || atoi(f1) != 1) continue;
        edTvType_t *t = &edtv.types[edtv.num_types++];
        snprintf(t->key, sizeof(t->key), "%s", pairs[i].key);
        Ed_TrigTypeName(t->key, t->label);
    }
    free(pairs);
}

/* JASS identifier validation: starts with letter, letters/digits/underscores only, unique among edt.t.vars. */
static bool Ed_TvNameValid(cstring_t name, int32_t skip) {
    if (!name || !isalpha((unsigned char)name[0])) return false;
    for (cstring_t p = name + 1; *p; p++)
        if (!isalnum((unsigned char)*p) && *p != '_') return false;
    FOR_LOOP(i, ARRAY_COUNT(edt.t.vars))
        if ((int32_t)i != skip && edt.t.vars[i].name && !strcmp(edt.t.vars[i].name, name)) return false;
    return true;
}

/* Open [VariableDialog] for a new variable (idx < 0) or an existing variable at idx. */
static void Ed_TvOpenEdit(int32_t idx) {
    Ed_TvLoadTypes();
    edtv.edit_idx = idx, edtv.editing = edtv.focus = true, edtv.type_idx = 0;
    if (idx < 0 || (uint32_t)idx >= ARRAY_COUNT(edt.t.vars)) {
        snprintf(edtv.name, sizeof(edtv.name), "Var%u", ARRAY_COUNT(edt.t.vars) + 1);
        edtv.is_array = nk_false, snprintf(edtv.size_text, sizeof(edtv.size_text), "1"), edtv.val_text[0] = '\0';
        return;
    }
    wtgVar_t const *v = &edt.t.vars[idx];
    snprintf(edtv.name, sizeof(edtv.name), "%s", v->name ? v->name : "");
    FOR_LOOP(i, edtv.num_types) if (v->type && !strcmp(edtv.types[i].key, v->type)) edtv.type_idx = i;
    edtv.is_array = v->array ? nk_true : nk_false;
    snprintf(edtv.size_text, sizeof(edtv.size_text), "%u", v->array && v->size ? v->size : 1u);
    snprintf(edtv.val_text, sizeof(edtv.val_text), "%s", v->init && v->value ? v->value : "");
}

/* Commit Add or Modify of edtv's form into edt.t.vars as one undoable CMD_TRIGGERS edit. */
static bool Ed_TvCommitEdit(void) {
    if (!Ed_TvNameValid(edtv.name, edtv.edit_idx)) {
        snprintf(ed.status, sizeof(ed.status), edtv.text[TV_BAD_NAME], edtv.name);
        fprintf(stderr, "editor: %s\n", ed.status);
        return false;
    }
    cstring_t const type = edtv.type_idx < edtv.num_types ? edtv.types[edtv.type_idx].key : "integer";
    uint32_t const arr = edtv.is_array ? 1u : 0u;
    int32_t const raw_sz = atoi(edtv.size_text);
    uint32_t const sz = arr ? (uint32_t)MAX(1, MIN(raw_sz, ED_TV_ARRAY_MAX)) : 1u;
    uint32_t const init = edtv.val_text[0] ? 1u : 0u;
    char *nc = strdup(edtv.name), *tc = strdup(type), *vc = strdup(init ? edtv.val_text : "");
    if (!nc || !tc || !vc) return free(nc), free(tc), free(vc), false;
    if (edtv.edit_idx < 0) {
        uint32_t const at = ARRAY_COUNT(edt.t.vars);
        wtgVar_t *grown = realloc(edt.t.vars, (at + 1) * sizeof(*grown));
        if (!grown) return free(nc), free(tc), free(vc), false;
        edt.t.vars = grown, ARRAY_COUNT(edt.t.vars) = at + 1;
        edt.t.vars[at] = (wtgVar_t){ nc, tc, 1, arr, sz, init, vc };
        edtv.sel = (int32_t)at;
        return Ed_TrigCommit(TS_UNDO_ADD_VAR, false);
    }
    wtgVar_t *v = &edt.t.vars[edtv.edit_idx];
    /* a new name goes into every use in the same edit: the uses kept the old one, and the script failed its check */
    char was[ED_MAX_STRING];
    snprintf(was, sizeof(was), "%s", v->name ? v->name : "");
    uint32_t const moved = strcmp(was, nc) ? Ed_TrigRefsRename(was, nc) : 0;
    free(v->name), free(v->type), free(v->value);
    *v = (wtgVar_t){ nc, tc, 1, arr, sz, init, vc };
    if (!Ed_TrigCommit(TS_UNDO_MODIFY_VAR, false)) return false;
    if (moved) Ed_TvUseRenamed(was, edtv.name, moved);
    return true;
}

/* ed_trig_var's edit: the Variable editor's form filled in and committed, so a variable made over the bridge is the one
 * OK makes, checked as the dialog checks it, an array's size refused rather than clamped. */
bool Ed_TrigSetVar(cstring_t name, cstring_t type, uint32_t size, cstring_t value, char *why, size_t whysz) {
    int32_t at = -1;
    uint32_t t = 0;
    if (!Ed_TrigEnsure()) return snprintf(why, whysz, "the map has no readable war3map.wtg/wct"), false;
    FOR_LOOP(i, ARRAY_COUNT(edt.t.vars)) if (edt.t.vars[i].name && !strcmp(edt.t.vars[i].name, name)) at = (int32_t)i;
    Ed_TvLoadTypes();
    while (t < edtv.num_types && strcmp(edtv.types[t].key, type)) t++;
    if (strlen(name) >= sizeof(edtv.name) || !Ed_TvNameValid(name, at)) return snprintf(why, whysz, "%s is no JASS name", name), false;
    if (t >= edtv.num_types) return snprintf(why, whysz, "%s is no type [TriggerTypes] gives a global", type), false;
    if (size > ED_TV_ARRAY_MAX) return snprintf(why, whysz, "an array holds at most %d", ED_TV_ARRAY_MAX), false;
    if (strlen(value) >= sizeof(edtv.val_text)) return snprintf(why, whysz, "the value is longer than %zu bytes", sizeof(edtv.val_text) - 1), false;
    edtv.edit_idx = at, edtv.type_idx = t, edtv.is_array = size ? nk_true : nk_false;
    snprintf(edtv.name, sizeof(edtv.name), "%s", name), snprintf(edtv.val_text, sizeof(edtv.val_text), "%s", value);
    snprintf(edtv.size_text, sizeof(edtv.size_text), "%u", size ? size : 1u);
    return Ed_TvCommitEdit() || (snprintf(why, whysz, "out of memory"), false);
}

/* Delete the selected variable as one undoable CMD_TRIGGERS edit. */
static void Ed_TvDelete(void) {
    if (edtv.sel < 0 || (uint32_t)edtv.sel >= ARRAY_COUNT(edt.t.vars)) return;
    wtgVar_t *v = &edt.t.vars[edtv.sel];
    free(v->name), free(v->type), free(v->value);
    uint32_t const last = --ARRAY_COUNT(edt.t.vars);
    memmove(v, v + 1, (last - (uint32_t)edtv.sel) * sizeof(*v));
    if (edtv.sel >= (int32_t)last) edtv.sel = (int32_t)last - 1;
    Ed_TrigCommit(TS_UNDO_DELETE_VAR, false);
}

/* Format a variable's type and initial value columns for [VariablesDialog]. */
static void Ed_TvFormat(wtgVar_t const *v, char type[3 * ED_MAX_STRING], char value[3 * ED_MAX_STRING]) {
    char name[ED_MAX_STRING], def[ED_MAX_STRING], key[ED_MAX_STRING] = "";
    cstring_t const line = Stb_IniCacheFind(&edt.data, "TriggerTypeDefaults", v->type);
    Ed_TrigTypeName(v->type, name);
    if (v->array) snprintf(type, 3 * ED_MAX_STRING, "%s %s (%u)", name, edt.text[TS_VAR_ARRAY], v->size);
    else snprintf(type, 3 * ED_MAX_STRING, "%s", name);
    if (v->init) snprintf(value, 3 * ED_MAX_STRING, "%s", v->value ? v->value : "");
    else if (W3_DataField(line, 1, key, sizeof(key)))
        Ed_Resolve(Ed_Strings(), key, def), snprintf(value, 3 * ED_MAX_STRING, "%s%s", def, edt.text[TS_NO_VALUE]);
    else if (W3_DataField(line, 0, key, sizeof(key)))
        snprintf(value, 3 * ED_MAX_STRING, "%s%s", key, edt.text[TS_NO_VALUE]);
    else value[0] = '\0';
}

static bool Ed_TvToolBtn(edTvIcon_t icon, edTvString_t tip, bool can) {
    struct nk_context *nk = ed.nk;
    struct nk_rect const b = nk_widget_bounds(nk);
    if (!can) Ed_Grey(true);
    bool const hit = edtv.icons[icon] ? nk_button_image(nk, nk_image_id((int)edtv.icons[icon])) : nk_button_label(nk, edtv.text[tip]);
    if (!can) Ed_Grey(false);
    if (nk_input_is_mouse_hovering_rect(&nk->input, b)) Ed_Tooltip(edtv.text[tip]);
    return hit && can;
}

/* Draw [VariableDialog] (Add or Edit one variable) placed from UI\WorldEditLayout.txt. */
static void Ed_TvDrawEdit(void) {
    struct nk_context *nk = ed.nk;
    edTvLay_t const *l = &edtv.lay;
    float const w = (float)l->dlg[0], h = (float)l->dlg[1];
    cstring_t const title = edtv.text[edtv.edit_idx < 0 ? TV_ADD : TV_EDIT];
    if (edtv.focus) nk_window_set_focus(nk, "variable_edit");
    bool const shown = Ed_DialogBegin("variable_edit", title, w, h);
    if (shown) {
        struct nk_mouse_button const *left = &nk->input.mouse.buttons[NK_BUTTON_LEFT];
        Ed_Put((float)l->name_lbl_p[0], (float)l->name_lbl_p[1], (float)l->name_lbl_s[0], (float)l->name_lbl_s[1]);
        nk_label(nk, edt.text[TS_VAR_NAME], NK_TEXT_LEFT);
        if (edtv.focus && !(left->clicked && left->down)) {
            nk_edit_focus(nk, NK_EDIT_FIELD), edtv.focus = false;
            nk->current->edit.sel_start = 0;
            nk->current->edit.sel_end = nk->current->edit.cursor = nk_utf_len(edtv.name, (int)strlen(edtv.name));
        }
        Ed_Put((float)l->name_ed_p[0], (float)l->name_ed_p[1], (float)l->name_ed_s[0], (float)l->name_ed_s[1]);
        nk_edit_string_zero_terminated(nk, NK_EDIT_FIELD, edtv.name, sizeof(edtv.name), NULL);
        Ed_Put((float)l->type_lbl_p[0], (float)l->type_lbl_p[1], (float)l->type_lbl_s[0], (float)l->type_lbl_s[1]);
        nk_label(nk, edt.text[TS_VAR_TYPE], NK_TEXT_LEFT);
        Ed_Put((float)l->type_mn_p[0], (float)l->type_mn_p[1], (float)l->type_mn_s[0], (float)l->type_mn_s[1]);
        cstring_t const cur = edtv.type_idx < edtv.num_types ? edtv.types[edtv.type_idx].label : "";
        if (nk_combo_begin_label(nk, cur, nk_vec2((float)l->type_mn_s[0], ED_TV_COMBO_H))) {
            Ed_EscapePopup();
            nk_layout_row_dynamic(nk, (float)ed.lay[LAY_LABEL].height, 1);
            FOR_LOOP(i, edtv.num_types)
                if (nk_combo_item_label(nk, edtv.types[i].label, NK_TEXT_LEFT)) edtv.type_idx = i;
            nk_combo_end(nk);
        }
        Ed_Put((float)l->arr_chk_p[0], (float)l->arr_chk_p[1], ED_TV_CHECK_W, ED_TV_CHECK_H);
        nk_checkbox_label(nk, edt.text[TS_VAR_ARRAY], &edtv.is_array);
        bool const sz_on = edtv.is_array && edt.t.version >= WTG_TFT;
        if (!sz_on) Ed_Grey(true);
        Ed_Put((float)l->arr_lbl_p[0], (float)l->arr_lbl_p[1], (float)l->arr_lbl_s[0], (float)l->arr_lbl_s[1]);
        nk_label(nk, edtv.text[TV_ARR_SIZE], NK_TEXT_LEFT);
        Ed_Put((float)l->arr_ed_p[0], (float)l->arr_ed_p[1], (float)l->arr_ed_s[0], (float)l->arr_ed_s[1]);
        nk_edit_string_zero_terminated(nk, sz_on ? NK_EDIT_FIELD : NK_EDIT_READ_ONLY, edtv.size_text, sizeof(edtv.size_text), nk_filter_decimal);
        if (!sz_on) Ed_Grey(false);
        Ed_Put((float)l->val_lbl_p[0], (float)l->val_lbl_p[1], (float)l->val_lbl_s[0], (float)l->val_lbl_s[1]);
        nk_label(nk, edt.text[TS_VAR_VALUE], NK_TEXT_LEFT);
        Ed_Put((float)l->val_btn_p[0], (float)l->val_btn_p[1], (float)l->val_btn_s[0], (float)l->val_btn_s[1]);
        nk_edit_string_zero_terminated(nk, NK_EDIT_FIELD, edtv.val_text, sizeof(edtv.val_text), NULL);
        Ed_Put((float)l->clr_btn_p[0], (float)l->clr_btn_p[1], (float)l->clr_btn_s[0], (float)l->clr_btn_s[1]);
        if (nk_button_label(nk, edtv.text[TV_CLEAR])) edtv.val_text[0] = '\0';
        int const hit = Ed_Buttons(w, h, (edString_t[]){ S_OK, S_CANCEL }, 2);
        if (hit == 0 && Ed_TvCommitEdit()) edtv.editing = false;
        else if (hit == 1) edtv.editing = false;
    }
    Ed_DialogEnd(shown);
}

void Ed_TrigVarsDialog(void) {
    struct nk_context *nk = ed.nk;
    if (!edtv.art_loaded) {
        FOR_LOOP(i, TVI_COUNT)
            edtv.icons[i] = edtv.art[i][0] ? Ed_ArtIcon(edtv.art[i]) : 0;
        edtv.art_loaded = true;
    }
    if (edtv.editing) return Ed_TvDrawEdit();
    if (Ed_TvUseAsking()) { /* World Editor's question before a variable still in use goes */
        if (Ed_TvUseDraw() == 1) Ed_TvDelete();
        return;
    }
    static edTrigString_t const heads[3] = { TS_VAR_NAME, TS_VAR_TYPE, TS_VAR_VALUE };
    float const w = (float)edt.vars.w, h = (float)edt.vars.h, b = (float)edt.vars_border;
    float const lab = (float)ed.lay[LAY_LABEL].height, top = b + ED_TV_TOOL + b;
    bool const shown = Ed_DialogBegin("variables", edt.text[TS_VARIABLES], w, h);
    if (shown) {
        bool const has_sel = edtv.sel >= 0 && (uint32_t)edtv.sel < ARRAY_COUNT(edt.t.vars);
        Ed_Put(b, b, ED_TV_TOOL, ED_TV_TOOL);
        if (Ed_TvToolBtn(TVI_ADD, TV_ADD, true)) Ed_TvOpenEdit(-1);
        Ed_Put(b + ED_TV_TOOL + b, b, ED_TV_TOOL, ED_TV_TOOL);
        if (Ed_TvToolBtn(TVI_EDIT, TV_EDIT, has_sel)) Ed_TvOpenEdit(edtv.sel);
        Ed_Put(b + 2 * (ED_TV_TOOL + b), b, ED_TV_TOOL, ED_TV_TOOL);
        if (Ed_TvToolBtn(TVI_DEL, TV_DEL, has_sel) && !Ed_TvUseAsk((uint32_t)edtv.sel)) Ed_TvDelete();
        float const bar = b + 3 * (ED_TV_TOOL + b) + b;
        Ed_TvUseBar(bar, b, w - bar - b, ED_TV_TOOL, has_sel ? edtv.sel : -1);
        Ed_Put(b, top, w - 2 * b, h - (float)edt.vars_bottom - top - b);
        uint32_t shown = 0, at = UINT32_MAX; /* rows drawn, and the chosen one's (after the heading's) */
        if (nk_group_begin(nk, "te_vars", NK_WINDOW_BORDER)) {
            float const cw = nk_window_get_content_region(nk).w;
            float const cols[4] = { cw * ED_TV_NAME, cw * ED_TV_COL, cw * ED_TV_COL, cw * (1.0f - ED_TV_NAME - 2 * ED_TV_COL) };
            nk_layout_row(nk, NK_STATIC, lab, 4, cols);
            FOR_LOOP(i, 3) nk_label(nk, edt.text[heads[i]], NK_TEXT_LEFT);
            nk_label(nk, Ed_TvUseHead(), NK_TEXT_RIGHT);
            FOR_LOOP(i, ARRAY_COUNT(edt.t.vars)) {
                char type[3 * ED_MAX_STRING], value[3 * ED_MAX_STRING], uses[16];
                bool const chosen = edtv.sel == (int32_t)i;
                if (!Ed_TvUseShown(i)) continue;
                if (chosen) at = shown + 1;
                shown++;
                Ed_TvFormat(&edt.t.vars[i], type, value), Ed_TvUseCount(i, uses, sizeof(uses));
                nk_layout_row(nk, NK_STATIC, lab, 4, cols);
                if (nk_select_label(nk, edt.t.vars[i].name, NK_TEXT_LEFT, chosen) != chosen) edtv.sel = (int32_t)i;
                struct nk_rect const b1 = nk_widget_bounds(nk);
                if (nk_input_is_mouse_click_in_rect(&nk->input, NK_BUTTON_LEFT, b1)) edtv.sel = (int32_t)i;
                nk_label(nk, type, NK_TEXT_LEFT);
                struct nk_rect const b2 = nk_widget_bounds(nk);
                if (nk_input_is_mouse_click_in_rect(&nk->input, NK_BUTTON_LEFT, b2)) edtv.sel = (int32_t)i;
                nk_label(nk, value, NK_TEXT_LEFT);
                nk_label(nk, uses, NK_TEXT_RIGHT);
            }
            nk_group_end(nk);
        }
        if (edtv.reveal && at != UINT32_MAX) Ed_TuiScroll("te_vars", at, h - (float)edt.vars_bottom - top - b);
        edtv.reveal = false;
        if (Ed_Buttons(w, h, (edString_t[]){ S_OK }, 1) == 0) ed.dialog = DLG_NONE;
    }
    Ed_DialogEnd(shown);
}
