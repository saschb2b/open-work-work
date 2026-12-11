/*
 * ed_misc.c - World Editor's Gameplay Constants and Game Interface (ed_misc.h, docs/editor/gameplay-constants.md):
 * the data of both kinds read with World Editor's strings, the dialog [MiscDataDialog] places, and its edit. The
 * dialog works on a copy of the map's war3mapMisc.txt or war3mapSkin.txt and of war3map.wts; OK makes what differs
 * one edit, Cancel drops the copies.
 */
#include "ed_misc.h"
#include "ed_object.h"
#include <stdlib.h>

/* TODO: World Editor 1.29.2's [MiscDataDialog] gives its buttons a height and no width, and its list no order: the
 * buttons are as wide as their texts and this pad each side, the fields stand by name. Not compared. */
#define ED_MISC_PAD 8.0f // pixels; room each side of a button's text

edMisc_t edmi = { .sel = -1 };

static cstring_t const ed_misc_kind_keys[W3M_KINDS][MK_COUNT] = {
    [W3M_MISC] = { "WESTRING_MISCDATADLG_USECUSTOMDATA", "WESTRING_MISCDATADLG_EDITVALUE" },
    [W3M_SKIN] = { "WESTRING_SKINDATADLG_USECUSTOMDATA", "WESTRING_SKINDATADLG_EDITVALUE" },
};

static cstring_t const ed_misc_keys[MS_COUNT] = {
    [MS_FIELDNAME] = "WESTRING_MISCDATADLG_FIELDNAME",
    [MS_FIELDVALUE] = "WESTRING_MISCDATADLG_FIELDVALUE",
    [MS_EDIT] = "WESTRING_MISCDATADLG_EDITBUTTON",
    [MS_RESET] = "WESTRING_MISCDATADLG_RESETBUTTON",
    [MS_RAW] = "WESTRING_MISCDATADLG_DISPLAYRAWDATA",
};

/* UI\SkinMetaData.slk gives its 545 texts no name of their own in 1.29.2 but one of these two words as displayName:
 * World Editor names such a field by the string beside it, a format whose %s is the field's standard text ("Text -
 * General - '%s'"). */
static struct {
    cstring_t display, key;
} const ed_misc_formats[] = {
    { "FrameDefDefault", "WESTRING_SKINVAL_FRAMEDEF_DEFAULT" },
    { "ErrorStringDefault", "WESTRING_SKINVAL_ERROR_DEFAULT" },
};

/* [MiscDataDialog]'s keys: where each number goes and how many it holds. */
static struct {
    cstring_t key;
    size_t at;
    uint32_t count;
} const ed_misc_layout[] = {
    { "Dlg_Size", offsetof(edMiscLayout_t, dlg), 2 },
    { "UseCustomCheck_Pos", offsetof(edMiscLayout_t, custom), 2 },
    { "RawDataCheck_Pos", offsetof(edMiscLayout_t, raw), 2 },
    { "Border", offsetof(edMiscLayout_t, border), 1 },
    { "ValueListY", offsetof(edMiscLayout_t, list_y), 1 },
    { "ButtonH", offsetof(edMiscLayout_t, button_h), 1 },
    { "BottomH", offsetof(edMiscLayout_t, bottom_h), 1 },
};

void Ed_MiscLayout(stbIniCache_t const *layout) {
    edmi.lay = (edMiscLayout_t){ 0 };
    FOR_LOOP(i, layout ? sizeof(ed_misc_layout) / sizeof(*ed_misc_layout) : 0) {
        int32_t *v = (int32_t *)((uint8_t *)&edmi.lay + ed_misc_layout[i].at);
        cstring_t const text = Stb_IniCacheFind(layout, "MiscDataDialog", ed_misc_layout[i].key);
        if (!text || sscanf(text, "%d , %d", &v[0], &v[ed_misc_layout[i].count - 1]) != (int)ed_misc_layout[i].count)
            fprintf(stderr, "editor: UI\\WorldEditLayout.txt has no %s in [MiscDataDialog]\n", ed_misc_layout[i].key);
    }
}

static void Ed_MiscClose(void) {
    if (edmi.work) W3_FreeFile(w3_misc_kinds[edmi.kind].codec, edmi.work);
    if (edmi.wts) W3_FreeFile(W3F_WTS, edmi.wts);
    FOR_LOOP(i, 2) free(edmi.before[i].bytes), edmi.before[i] = (edBytes_t){ 0 };
    edmi.work = NULL, edmi.wts = NULL, edmi.editing = false, edmi.sel = -1;
}

void Ed_FreeMisc(void) {
    Ed_MiscClose();
    FOR_LOOP(k, W3M_KINDS) W3_FreeMiscData(&edmi.data[k]), free(edmi.labels[k]), free(edmi.order[k]);
    edmi = (edMisc_t){ .sel = -1, .lay = edmi.lay };
}

/* A field's World Editor name into out (ED_MAX_STRING bytes): its displayName's string, or for a text without one
 * the format its displayName stands for, filled with the field's standard text. */
static void Ed_MiscName(stbIniCache_t const *strings, w3MiscData_t const *d, w3MiscField_t const *f, char *out) {
    char fmt[ED_MAX_STRING], base[W3M_MAX_VALUE];
    cstring_t const display = f->display ? f->display : "";
    FOR_LOOP(i, sizeof(ed_misc_formats) / sizeof(*ed_misc_formats)) {
        if (strcmp(display, ed_misc_formats[i].display)) continue;
        Ed_Resolve(strings, ed_misc_formats[i].key, fmt);
        W3_MiscBase(d, f, base, sizeof(base));
        return Ed_ObjFill(out, ED_MAX_STRING, fmt, base);
    }
    Ed_Resolve(strings, display, out);
}

void Ed_LoadMisc(stbIniCache_t const *strings) {
    Ed_FreeMisc();
    FOR_LOOP(t, MS_COUNT) Ed_Resolve(strings, ed_misc_keys[t], edmi.shared[t]);
    FOR_LOOP(k, W3M_KINDS) {
        w3MiscData_t *d = &edmi.data[k];
        FOR_LOOP(t, MK_COUNT) Ed_Resolve(strings, ed_misc_kind_keys[k][t], edmi.text[k][t]);
        *d = (w3MiscData_t){ .read = ed.ei.FS_ReadFile, .release = ed.ei.FS_FreeFile };
        if (!W3_LoadMiscData(d, k)) continue;
        uint32_t const n = ARRAY_COUNT(d->fields);
        edmi.labels[k] = calloc(n, sizeof(*edmi.labels[k])), edmi.order[k] = calloc(n, sizeof(*edmi.order[k]));
        if (!edmi.labels[k] || !edmi.order[k]) {
            fprintf(stderr, "editor: out of memory for the %u fields of %s\n", n, w3_misc_kinds[k].meta);
            W3_FreeMiscData(d);
            continue;
        }
        FOR_LOOP(i, n) {
            uint32_t j = i;
            Ed_MiscName(strings, d, &d->fields[i], edmi.labels[k][i]);
            for (; j && strcasecmp(edmi.labels[k][edmi.order[k][j - 1]], edmi.labels[k][i]) > 0; j--)
                edmi.order[k][j] = edmi.order[k][j - 1];
            edmi.order[k][j] = i;
        }
    }
}

static edBytes_t Ed_MiscCopy(uint8_t const *bytes, uint32_t n) {
    edBytes_t b = { .bytes = n ? malloc(n) : NULL };
    if (b.bytes) memcpy(b.bytes, bytes, n), ARRAY_COUNT(b.bytes) = n;
    else if (n) fprintf(stderr, "editor: out of memory for %u bytes of a map file\n", n);
    return b;
}

static bool Ed_MiscSame(edBytes_t const *a, edBytes_t const *b) {
    uint32_t const n = ARRAY_COUNT(a->bytes);
    return n == ARRAY_COUNT(b->bytes) && (!n || !memcmp(a->bytes, b->bytes, n));
}

/* The menu's item: the dialog on copies of the map's file (none: an empty one, "use custom" off) and war3map.wts. */
static void Ed_MiscOpen(w3MiscKind_t kind) {
    w3MiscKindInfo_t const *k = &w3_misc_kinds[kind];
    w3MapFile_t const *mf = W3Map_Find(&ed.doc.map, k->file), *mw = W3Map_Find(&ed.doc.map, "war3map.wts");
    blobFile_t const *blob = mf ? mf->data : NULL;
    char err[160] = "";
    Ed_MiscClose();
    if (!ARRAY_COUNT(edmi.data[kind].fields)) return Ed_Fail(S_ERROR_SYSTEM, k->meta, "the data has no such fields");
    if (mf && !blob) return Ed_Fail(S_ERROR_SYSTEM, k->file, "kept as read: %s", mf->note);
    if (mw && !mw->data) fprintf(stderr, "editor: %s keeps war3map.wts as read: texts go into %s\n", ed.doc.path, k->file);
    edmi.kind = kind, edmi.had = edmi.custom = mf != NULL;
    if (blob) edmi.before[0] = Ed_MiscCopy(blob->bytes, ARRAY_COUNT(blob->bytes));
    edmi.work = W3_DecodeFile(k->codec, edmi.before[0].bytes, ARRAY_COUNT(edmi.before[0].bytes), &ed.doc.map.ctx, err, sizeof(err));
    if (edmi.work && mw && mw->data && W3_EncodeFile(W3F_WTS, mw->data, &edmi.before[1].bytes, &ARRAY_COUNT(edmi.before[1].bytes), err, sizeof(err)))
        edmi.wts = W3_DecodeFile(W3F_WTS, edmi.before[1].bytes, ARRAY_COUNT(edmi.before[1].bytes), &ed.doc.map.ctx, err, sizeof(err));
    if (!edmi.work || (mw && mw->data && !edmi.wts)) return Ed_MiscClose(), Ed_Fail(S_ERROR_SYSTEM, k->file, "%s", err);
    ed.dialog = DLG_MISC;
}

void Ed_CmdGameConstants(void) { Ed_MiscOpen(W3M_MISC); }
void Ed_CmdGameInterface(void) { Ed_MiscOpen(W3M_SKIN); }

bool Ed_MiscValue(uint32_t field, char *out, size_t size) {
    w3MiscData_t const *d = &edmi.data[edmi.kind];
    w3MiscField_t const *f = &d->fields[field];
    if (edmi.custom && W3_TxtGet(edmi.work, f->section, f->field, out, size)) return true;
    W3_MiscBase(d, f, out, size);
    return false;
}

bool Ed_MiscSet(uint32_t field, cstring_t text) {
    w3MiscField_t const *f = &edmi.data[edmi.kind].fields[field];
    if (!W3_MiscValid(f, text))
        return Ed_Fail(S_ERROR_SYSTEM, f->field, "%s takes no \"%s\" (%s, %s to %s)", f->field, text, f->type, f->minv ? f->minv : "", f->maxv ? f->maxv : ""), false;
    if (!W3_MiscSet(edmi.work, f, text, edmi.wts)) return Ed_Fail(S_ERROR_SYSTEM, f->field, "out of memory"), false;
    return true;
}

void Ed_MiscReset(uint32_t field) {
    w3MiscField_t const *f = &edmi.data[edmi.kind].fields[field];
    W3_TxtUnset(edmi.work, f->section, f->field);
}

void Ed_MiscCancel(void) { Ed_MiscClose(), ed.dialog = DLG_NONE; }

/* The document's war3map.wts takes the bytes' contents; logged when they do not read. */
static void Ed_MiscTakeWts(edBytes_t const *b) {
    char err[160] = "";
    w3MapFile_t *doc = W3Map_Find(&ed.doc.map, "war3map.wts");
    wtsFile_t *file = doc && doc->data ? W3_DecodeFile(W3F_WTS, b->bytes, ARRAY_COUNT(b->bytes), &ed.doc.map.ctx, err, sizeof(err)) : NULL, old;
    if (!file) {
        fprintf(stderr, "editor: war3map.wts as the edit wrote it does not read: %s\n", err);
        return;
    }
    old = *(wtsFile_t *)doc->data, *(wtsFile_t *)doc->data = *file, *file = old;
    W3_FreeFile(W3F_WTS, file);
}

void Ed_MiscApply(struct edMiscCmd const *c, bool forward) {
    w3MiscKindInfo_t const *k = &w3_misc_kinds[c->kind];
    edBytes_t const *b = &c->file[0][forward];
    w3MapFile_t *doc = W3Map_Find(&ed.doc.map, k->file);
    blobFile_t *blob = doc ? doc->data : c->has[forward] ? calloc(1, sizeof(*blob)) : NULL;
    edBytes_t const copy = c->has[forward] && blob ? Ed_MiscCopy(b->bytes, ARRAY_COUNT(b->bytes)) : (edBytes_t){ 0 };
    if (!c->has[forward] && doc) W3Map_Remove(&ed.doc.map, doc);
    else if (c->has[forward] && blob) {
        free(blob->bytes), blob->bytes = copy.bytes, ARRAY_COUNT(blob->bytes) = ARRAY_COUNT(copy.bytes);
        if (!doc && !W3Map_AddData(&ed.doc.map, k->file, blob))
            Ed_Fail(S_ERROR_SYSTEM, k->file, "out of memory for a new file"), W3_FreeFile(k->codec, blob);
    }
    if (!Ed_MiscSame(&c->file[1][0], &c->file[1][1])) Ed_MiscTakeWts(&c->file[1][forward]);
}

void Ed_MiscFree(struct edMiscCmd *c) {
    if (!c) return;
    FOR_LOOP(i, 2) free(c->file[i][0].bytes), free(c->file[i][1].bytes);
    free(c);
}

/* OK: what differs from the map's file and war3map.wts as the dialog opened becomes one edit; nothing that differs,
 * no edit. Without "use custom" the map has no file and war3map.wts keeps what it held. */
void Ed_MiscOK(void) {
    char err[160] = "";
    struct edMiscCmd *c = calloc(1, sizeof(*c));
    if (!c) return Ed_Fail(S_ERROR_SYSTEM, w3_misc_kinds[edmi.kind].file, "out of memory");
    c->kind = edmi.kind, c->has[0] = edmi.had, c->has[1] = edmi.custom;
    FOR_LOOP(i, 2) c->file[i][0] = edmi.before[i], edmi.before[i] = (edBytes_t){ 0 };
    if (edmi.custom) c->file[0][1] = Ed_MiscCopy(edmi.work->bytes, ARRAY_COUNT(edmi.work->bytes));
    if (!edmi.custom || !edmi.wts) c->file[1][1] = Ed_MiscCopy(c->file[1][0].bytes, ARRAY_COUNT(c->file[1][0].bytes));
    else if (!W3_EncodeFile(W3F_WTS, edmi.wts, &c->file[1][1].bytes, &ARRAY_COUNT(c->file[1][1].bytes), err, sizeof(err)))
        return Ed_MiscFree(c), Ed_MiscCancel(), Ed_Fail(S_ERROR_SYSTEM, "war3map.wts", "%s", err);
    bool const same = c->has[0] == c->has[1] && Ed_MiscSame(&c->file[0][0], &c->file[0][1]) && Ed_MiscSame(&c->file[1][0], &c->file[1][1]);
    Ed_MiscCancel();
    if (same) return Ed_MiscFree(c);
    Ed_MiscApply(c, true);
    Ed_Push(&(edCmd_t){ .kind = CMD_MISC, .layer = (edLayer_t)c->kind, .rec.misc = c });
}

/* ------------------------------------------------------------------------------------------------ the dialog */

/* A field's name as the list shows it: World Editor's, or in raw data its section and key. */
static void Ed_MiscLabel(uint32_t field, char *out, size_t size) {
    w3MiscField_t const *f = &edmi.data[edmi.kind].fields[field];
    if (edmi.raw) snprintf(out, size, "%s - %s", f->section ? f->section : "", f->field ? f->field : "");
    else snprintf(out, size, "%s", edmi.labels[edmi.kind][field]);
}

/* A value as the list shows it and the value dialog edits it: a war3map.wts reference's text, and in the list a
 * flag as World Editor's True or False; in raw data as stored. */
static void Ed_MiscShown(uint32_t field, bool list, char *out, size_t size) {
    w3MiscField_t const *f = &edmi.data[edmi.kind].fields[field];
    char value[W3M_MAX_VALUE];
    Ed_MiscValue(field, value, sizeof(value));
    if (edmi.raw && list) snprintf(out, size, "%s", value);
    else if (list && f->form == W3M_BOOL && *value) snprintf(out, size, "%s", edoe.shared[atoi(value) ? OT_TRUE : OT_FALSE]);
    else snprintf(out, size, "%s", W3_TextOf(edmi.wts, value));
}

static void Ed_MiscEdit(void) {
    Ed_MiscShown((uint32_t)edmi.sel, false, edmi.value, sizeof(edmi.value));
    edmi.editing = edmi.focus = true;
}

/* The value dialog, [StringDialog] sized as the Object Editor's: a check box for a flag, else a text field; OK (or
 * Enter in the field) sets the value when it changed and is one the field takes, else the dialog stays. */
static void Ed_MiscValueDialog(void) {
    struct nk_context *nk = ed.nk;
    edLayout_t const *s = &ed.lay[LAY_STRING];
    w3MiscField_t const *f = &edmi.data[edmi.kind].fields[edmi.sel];
    float const w = (float)s->dlg[0], h = (float)s->dlg[1], x = (float)s->edit_pos[0], y = (float)s->edit_pos[1];
    char title[3 * ED_MAX_STRING], label[2 * ED_MAX_STRING], was[W3M_MAX_VALUE];
    bool enter = false;
    Ed_MiscLabel((uint32_t)edmi.sel, label, sizeof(label));
    Ed_ObjFill(title, sizeof(title), edmi.text[edmi.kind][MK_EDITVALUE], label);
    bool const shown = Ed_DialogBegin("miscvalue", title, w, h);
    if (shown) {
        Ed_Put(x, y, (float)s->edit_size[0], (float)s->edit_size[1]);
        if (f->form == W3M_BOOL) {
            nk_bool on = atoi(edmi.value) != 0;
            nk_checkbox_label(nk, label, &on);
            snprintf(edmi.value, sizeof(edmi.value), "%d", on ? 1 : 0);
        } else {
            struct nk_mouse_button const *left = &nk->input.mouse.buttons[NK_BUTTON_LEFT];
            /* not in a frame with the press or the Enter that opened the dialog: either would take the focus away */
            if (edmi.focus && !(left->clicked && left->down) && !nk_input_is_key_pressed(&nk->input, NK_KEY_ENTER))
                nk_edit_focus(nk, NK_EDIT_FIELD), edmi.focus = false;
            enter = nk_edit_string_zero_terminated(nk, NK_EDIT_FIELD | NK_EDIT_SIG_ENTER, edmi.value, sizeof(edmi.value), NULL) & NK_EDIT_COMMITED;
        }
        int const hit = Ed_Buttons(w, h, (edString_t[]){ S_OK, S_CANCEL }, 2);
        Ed_MiscShown((uint32_t)edmi.sel, false, was, sizeof(was));
        if (hit == 1 || ((hit == 0 || enter) && (!strcmp(was, edmi.value) || Ed_MiscSet((uint32_t)edmi.sel, edmi.value))))
            edmi.editing = false;
    }
    Ed_DialogEnd(shown);
}

/* The list: World Editor's column heads, then each field's name and value by name, a value of the map's own in the
 * changed colour. A click chooses a field, a double click edits it; without "use custom" the list is grey and no
 * field is edited. */
static void Ed_MiscList(void) {
    struct nk_context *nk = ed.nk;
    float const h = (float)ed.lay[LAY_LABEL].height;
    struct nk_color const changed = nk_rgb(ED_OBJ_CHANGED_R, 0, ED_OBJ_CHANGED_B);
    nk_layout_row_dynamic(nk, h, 2);
    nk_label(nk, edmi.shared[MS_FIELDNAME], NK_TEXT_LEFT);
    nk_label(nk, edmi.shared[MS_FIELDVALUE], NK_TEXT_LEFT);
    if (!edmi.custom) Ed_Grey(true);
    FOR_LOOP(i, ARRAY_COUNT(edmi.data[edmi.kind].fields)) {
        uint32_t const field = edmi.order[edmi.kind][i];
        char label[2 * ED_MAX_STRING], value[W3M_MAX_VALUE];
        bool const chosen = edmi.sel == (int32_t)field;
        nk_layout_row_dynamic(nk, h, 2);
        bool const twice = nk_input_is_mouse_click_in_rect(&nk->input, NK_BUTTON_DOUBLE, nk_widget_bounds(nk));
        Ed_MiscLabel(field, label, sizeof(label));
        Ed_MiscShown(field, true, value, sizeof(value));
        if (!edmi.custom) nk_label(nk, label, NK_TEXT_LEFT); /* nothing to choose: a label takes the grey */
        else if (nk_select_label(nk, label, NK_TEXT_LEFT, chosen) != chosen || twice) edmi.sel = (int32_t)field;
        if (Ed_MiscValue(field, (char[W3M_MAX_VALUE]){ 0 }, W3M_MAX_VALUE)) nk_label_colored(nk, value, NK_TEXT_LEFT, changed);
        else nk_label(nk, value, NK_TEXT_LEFT);
        if (twice && edmi.custom) Ed_MiscEdit();
    }
    if (!edmi.custom) Ed_Grey(false);
}

/* A check box at x, y, as wide as its text. */
static void Ed_MiscCheck(float x, float y, cstring_t text, bool *on) {
    nk_bool now = *on;
    Ed_Put(x, y, Ed_TextWidth(text) + ED_CHECK_W, (float)ed.lay[LAY_LABEL].height);
    nk_checkbox_label(ed.nk, text, &now);
    *on = now;
}

void Ed_MiscFrame(void) {
    struct nk_context *nk = ed.nk;
    edMiscLayout_t const *l = &edmi.lay;
    float const w = (float)l->dlg[0], h = (float)l->dlg[1], b = (float)l->border;
    if (!edmi.work) return Ed_MiscCancel();
    if (edmi.editing && edmi.sel >= 0) return Ed_MiscValueDialog();
    bool const shown = Ed_DialogBegin("misc", Ed_Text(edmi.kind == W3M_SKIN ? S_SKINDATA : S_MISCDATA), w, h);
    if (shown) {
        float x = b;
        bool const can = edmi.custom && edmi.sel >= 0;
        bool const own = can && Ed_MiscValue((uint32_t)edmi.sel, (char[W3M_MAX_VALUE]){ 0 }, W3M_MAX_VALUE);
        Ed_MiscCheck((float)l->custom[0], (float)l->custom[1], edmi.text[edmi.kind][MK_USECUSTOM], &edmi.custom);
        Ed_Put(b, (float)l->list_y, w - 2 * b, h - (float)l->list_y - (float)l->bottom_h);
        if (nk_group_begin(nk, "misclist", NK_WINDOW_BORDER)) Ed_MiscList(), nk_group_end(nk);
        FOR_LOOP(i, 2) {
            cstring_t const text = edmi.shared[i ? MS_RESET : MS_EDIT];
            float const bw = Ed_TextWidth(text) + 2 * ED_MISC_PAD;
            bool const on = i ? own : can;
            Ed_Put(x, h - (float)l->bottom_h + b, bw, (float)l->button_h), x += bw + b;
            if (!on) Ed_Grey(true);
            bool const hit = nk_button_label(nk, text);
            if (!on) Ed_Grey(false);
            if (hit && on && i) Ed_MiscReset((uint32_t)edmi.sel);
            else if (hit && on) Ed_MiscEdit();
        }
        Ed_MiscCheck((float)l->raw[0], h - (float)l->raw[1], edmi.shared[MS_RAW], &edmi.raw);
        int const hit = Ed_Buttons(w, h, (edString_t[]){ S_OK, S_CANCEL }, 2);
        if (hit == 0) Ed_MiscOK();
        else if (hit == 1) Ed_MiscCancel();
    }
    Ed_DialogEnd(shown);
}
