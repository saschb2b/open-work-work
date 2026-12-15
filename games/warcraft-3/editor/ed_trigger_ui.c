/*
 * ed_trigger_ui.c - the Trigger Editor's window (docs/editor/triggers.md): its toolbar (Variables, New Category, New
 * Trigger, New Trigger Comment), the tree of the map, its categories and their triggers, and beside it what the
 * chosen row holds: the map's custom script code and its comment; a trigger's Enabled and Initially On, its comment
 * and its events, conditions and actions in words, or a custom-text trigger's script. A right click on the tree
 * opens World Editor's menu for it; a row dragged onto another moves it; the Variables dialog lists the variables.
 * TODO: UI\WorldEditLayout.txt has no section for this window (its parts are placed by World Editor's code), so the
 * arrangement here is the editor's own, in Nuklear's metrics: the tree takes ED_TUI_TREE of the width. Not compared
 * with World Editor by shot. The Variables dialog takes [VariablesDialog]'s size.
 */
#include "ed_trigger_local.h"
#include "ed_trigfuncs.h"
#include "ed_trigblocks.h"
#include "ed_trigvars.h"
#include "ed_trigcheck.h"
#include "ed_trigrefs.h"
#include "ed_trigsearch.h"
#include "ed_chrome.h"
#include "ed_escape.h"
#include "ed_fit.h"
#include "ed_object.h"
#include "ed_workspace.h"

#define ED_TUI_TREE 0.28f   // of the window's width: the tree; World Editor's splitter starts near a quarter
#define ED_TUI_ICON 16.0f   // pixels; World Editor's tree and toolbar icons (WorldEditUI) are 16 by 16
#define ED_TUI_TOOL 24.0f   // pixels; a toolbar button: the icon with 4 pixels around it
#define ED_TUI_NOTE_ROWS 4  // text rows of a comment box (a trigger's, the custom script's) before it scrolls
#define ED_TUI_SHUT 256     // categories that can be closed at once; a map of 1.29.2 has 40 at most
#define ED_TUI_MENU_W 240.0f // pixels; the tree's menu: its longest item in the German data is 31 letters
#define ED_TUI_FUNC 1024    // bytes of one function in words; a longer one is cut
#define ED_TUI_NONE (-2)    // no row: nothing pressed, nothing under the pointer (ED_TRIG_ROOT is -1)

/* The window's texts: a trigger's comment and custom text, the custom script code's comment and the code. */
typedef enum { TF_DESC, TF_TEXT, TF_NOTE, TF_CODE, TF_COUNT } edTuiField_t;

/* A function whose nested functions stand in named lists; any other holds one list, a loop's actions. */
typedef struct {
    cstring_t name;
    uint32_t count;
    edTrigString_t groups[3];
} edTuiSubs_t;

static edTuiSubs_t const ed_tui_subs[] = {
    { "IfThenElseMultiple", 3, { TS_SUB_IF, TS_SUB_THEN, TS_SUB_ELSE } },
    { "AndMultiple", 1, { TS_SUB_ANDOR } },
    { "OrMultiple", 1, { TS_SUB_ANDOR } },
    { NULL, 1, { TS_SUB_LOOP } },
};

static struct {
    struct nk_text_edit edit[TF_COUNT];
    bool init, art;
    uint32_t gen[TF_COUNT];     /* edt.gen each text was loaded at */
    int32_t of[TF_COUNT];       /* and the row it was loaded for */
    int32_t active;             /* the text typed into last: typing into another begins another edit */
    uint32_t drawn;             /* bit f: text f was drawn this frame; one that was not no longer takes the keys */
    char name[ED_MAX_STRING];   /* the name being typed over the chosen row */
    bool renaming, focus;       /* the chosen row shows the name field; it takes the keyboard on its next frame */
    uint32_t shut[ED_TUI_SHUT]; /* ids of the categories shown closed */
    uint32_t num_shut;
    int32_t press, hover;       /* the row the left button went down on, and the row under the pointer */
    struct nk_rect tree, funcs; /* the tree's and function list's places, for their right-click menus */
    int32_t menu;               /* 1: tree menu, 2: function list menu (Nuklear keeps one contextual popup per window) */
    bool reveal;                /* the chosen row was chosen from outside: the tree scrolls to it this frame */
    uint32_t rows, at;          /* rows the tree drew this frame, and the chosen one's number among them */
    uint32_t lines, fat;        /* rows the function list drew, and the number of the one it scrolls to */
    int32_t want;               /* the function the list scrolls to this frame, -1 for none */
} tui = { .active = -1, .press = ED_TUI_NONE, .hover = ED_TUI_NONE };

bool Ed_TrigTyping(void) {
    if (!Ed_TrigShown()) return false;
    FOR_LOOP(f, TF_COUNT) if (tui.init && tui.edit[f].active) return true;
    return tui.renaming || Ed_TrigFilterTyping();
}

static void Ed_TuiSelect(int32_t sel) {
    if (sel != edt.sel) Ed_TrigEndRun(), tui.renaming = false;
    edt.sel = sel;
}

void Ed_TrigAskRename(void) {
    wtgTrigger_t const *g = Ed_TrigSel();
    wtgCategory_t const *c = Ed_TrigSelCategory();
    if (!g && !c) return;
    snprintf(tui.name, sizeof(tui.name), "%s", g ? g->name : c->name);
    tui.renaming = tui.focus = true;
}

void Ed_TrigAskVariables(void) { Ed_BlockDismiss(), Ed_TrigFuncsReset(), ed.dialog = DLG_TRIGGER; }

/* The model's text behind a field: its bytes and how many, without a closing NUL. */
static cstring_t Ed_TuiGet(edTuiField_t f, uint32_t *len) {
    wtgTrigger_t const *g = Ed_TrigSel();
    cstring_t const text = f == TF_DESC ? (g ? g->desc : NULL) : f == TF_TEXT ? (g ? (cstring_t)g->text : NULL) :
                           f == TF_NOTE ? edt.t.note : (cstring_t)edt.t.code;
    uint32_t const max = f == TF_TEXT ? (g ? ARRAY_COUNT(g->text) : 0) : f == TF_CODE ? ARRAY_COUNT(edt.t.code) : UINT32_MAX;
    *len = text ? (uint32_t)strnlen(text, max) : 0;
    return text ? text : "";
}

/* The field's text into the model, closed by a NUL as both files hold it; false, said, without memory. */
static bool Ed_TuiSet(edTuiField_t f, char const *text, uint32_t len) {
    wtgTrigger_t *g = Ed_TrigSel();
    char *copy = malloc(len + 1);
    if (!copy || ((f == TF_DESC || f == TF_TEXT) && !g))
        return free(copy), Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for %u bytes of a trigger's text", len), false;
    memcpy(copy, text, len), copy[len] = '\0';
    if (f == TF_DESC) free(g->desc), g->desc = copy;
    else if (f == TF_NOTE) free(edt.t.note), edt.t.note = copy;
    else if (f == TF_TEXT) free(g->text), g->text = (uint8_t *)copy, ARRAY_COUNT(g->text) = len + 1;
    else free(edt.t.code), edt.t.code = (uint8_t *)copy, ARRAY_COUNT(edt.t.code) = len + 1;
    return true;
}

/* One of the window's texts, h pixels high, with line numbers when it is script: loaded from the triggers when they
 * were read again or another row is chosen; a change goes into the triggers as part of the run of typing. */
static void Ed_TuiText(edTuiField_t f, float h, bool script) {
    struct nk_text_edit *e = &tui.edit[f];
    uint32_t had;
    cstring_t const now = Ed_TuiGet(f, &had);
    if (!tui.init) {
        FOR_LOOP(i, TF_COUNT) nk_textedit_init_default(&tui.edit[i]);
        tui.init = true;
    }
    if (tui.gen[f] != edt.gen || tui.of[f] != edt.sel) {
        nk_str_clear(&e->string);
        if (had && nk_str_append_text_char(&e->string, now, (int)had) <= 0)
            fprintf(stderr, "editor: the %u bytes of a trigger's text do not fit in the window's text\n", had);
        e->cursor = e->select_start = e->select_end = 0, e->scrollbar = nk_vec2(0, 0);
        tui.gen[f] = edt.gen, tui.of[f] = edt.sel;
    }
    tui.drawn |= 1u << f;
    if (script) Ed_ScriptBox(e, h);
    else nk_layout_row_dynamic(ed.nk, h, 1), nk_edit_buffer(ed.nk, NK_EDIT_BOX, e, nk_filter_default);
    char const *text = nk_str_get_const(&e->string);
    uint32_t const len = (uint32_t)nk_str_len_char(&e->string);
    if (len == had && (!len || !memcmp(text, now, len))) return;
    if (tui.active != (int32_t)f) Ed_TrigEndRun(), tui.active = (int32_t)f;
    if (Ed_TuiSet(f, text, len)) Ed_TrigCommit(TS_UNDO_MODIFY_TRIGGER, true);
}

static bool Ed_TuiIsShut(uint32_t id) {
    FOR_LOOP(i, tui.num_shut) if (tui.shut[i] == id) return true;
    return false;
}

static void Ed_TuiToggle(uint32_t id) {
    FOR_LOOP(i, tui.num_shut) if (tui.shut[i] == id) {
        tui.shut[i] = tui.shut[--tui.num_shut];
        return;
    }
    if (tui.num_shut < ED_TUI_SHUT) tui.shut[tui.num_shut++] = id;
}

void Ed_TrigReveal(int32_t sel) {
    wtgTrigger_t const *g = sel >= 0 && sel < ED_TRIG_CATEGORY && (uint32_t)sel < ARRAY_COUNT(edt.t.triggers) ? &edt.t.triggers[sel] : NULL;
    if (g && Ed_TuiIsShut(g->category)) Ed_TuiToggle(g->category);
    Ed_TuiSelect(sel), tui.reveal = true;
}

/* An icon's cell: the texture, or the gap where the data names none. */
static void Ed_TuiIcon(uint32_t gl) {
    if (gl) nk_image(ed.nk, nk_image_id((int)gl));
    else nk_spacing(ed.nk, 1);
}

/* One row of the tree: its open or closed mark (shut 0 or 1; -1 for a row without one), its icon and its name, or
 * the name field while it is renamed. A click chooses it; the pointer over it and the button going down on it are
 * kept for the drag and the menu. */
static void Ed_TuiRow(uint32_t depth, uint32_t icon, cstring_t text, int32_t id, int shut, uint32_t cat) {
    struct nk_context *nk = ed.nk;
    struct nk_input const *in = &nk->input;
    struct nk_style_button flat = nk->style.button;
    float const h = (float)ed.lay[LAY_LABEL].height, pad = nk->style.selectable.padding.x;
    bool const chosen = edt.sel == id, field = chosen && tui.renaming;
    cstring_t const badge = id >= 0 && id < ED_TRIG_CATEGORY ? Ed_TrigCheckBadge(id) : NULL; /* not in the script */
    flat.border = 0, flat.normal = flat.hover = flat.active = nk_style_item_color(nk->style.window.background);
    if (chosen) tui.at = tui.rows;
    tui.rows++;
    nk_layout_row_begin(nk, NK_STATIC, h, badge ? 5 : 4);
    nk_layout_row_push(nk, (float)depth * ED_TUI_ICON + 1), nk_spacing(nk, 1);
    nk_layout_row_push(nk, ED_TUI_ICON);
    if (shut < 0) nk_spacing(nk, 1);
    else if (nk_button_symbol_styled(nk, &flat, shut ? NK_SYMBOL_TRIANGLE_RIGHT : NK_SYMBOL_TRIANGLE_DOWN)) Ed_TuiToggle(cat);
    nk_layout_row_push(nk, ED_TUI_ICON), Ed_TuiIcon(icon);
    nk_layout_row_push(nk, field ? MAX(Ed_TextWidth(tui.name) + 6 * pad, 8 * ED_TUI_ICON) : Ed_TextWidth(text) + 4 * pad);
    struct nk_rect const b = nk_widget_bounds(nk);
    if (nk_input_is_mouse_hovering_rect(in, b)) tui.hover = id;
    if (nk_input_has_mouse_click_down_in_rect(in, NK_BUTTON_LEFT, b, nk_true)) tui.press = id;
    if (nk_input_is_mouse_click_in_rect(in, NK_BUTTON_RIGHT, b)) Ed_TuiSelect(id);
    if (field) {
        struct nk_mouse_button const *left = &in->mouse.buttons[NK_BUTTON_LEFT];
        if (tui.focus && !(left->clicked && left->down)) nk_edit_focus(nk, NK_EDIT_FIELD), tui.focus = false;
        nk_flags const got = nk_edit_string_zero_terminated(nk, NK_EDIT_FIELD | NK_EDIT_SIG_ENTER, tui.name, sizeof(tui.name), NULL);
        if (got & NK_EDIT_COMMITED) tui.renaming = !Ed_TrigRename(tui.name);
        else if (got & NK_EDIT_DEACTIVATED) tui.renaming = false;
    } else if (nk_select_label(nk, text, NK_TEXT_LEFT, chosen) != chosen) Ed_TuiSelect(id);
    if (badge) Ed_TrigCheckMark(badge);
    nk_layout_row_end(nk);
}

/* A disabled trigger's row in the grey of what cannot be used (Ed_Grey's colour), without Ed_Grey's disabling the
 * widget: the row is still chosen, renamed and dragged. */
static void Ed_TuiGrey(bool on) {
    struct nk_style_selectable *s = &ed.nk->style.selectable;
    struct nk_color *const text[] = { &s->text_normal, &s->text_hover, &s->text_pressed, &s->text_normal_active, &s->text_hover_active, &s->text_pressed_active };
    struct nk_color grey;
    Ed_Grey(true), grey = ed.nk->style.text.color, Ed_Grey(false);
    FOR_LOOP(i, sizeof(text) / sizeof(*text))
        if (on) nk_style_push_color(ed.nk, text[i], grey);
        else nk_style_pop_color(ed.nk);
}

static uint32_t Ed_TuiTriggerIcon(wtgTrigger_t const *g) {
    return edt.icons[g->comment ? TI_COMMENT : !g->enabled ? TI_TRIGGER_DISABLED : g->off ? TI_TRIGGER_OFF : TI_TRIGGER];
}

/* Whether a category holds a trigger the filter lets through. */
static bool Ed_TuiCatShown(wtgCategory_t const *cat) {
    if (Ed_TrigFilterMatch(cat->name)) return true;
    FOR_EACH_ARRAY(wtgTrigger_t, g, edt.t.triggers) if (g->category == cat->id && Ed_TrigFilterMatch(g->name)) return true;
    return false;
}

/* The tree: the filter field, the map, each category in the file's order and under an open one its triggers in the
 * file's order. While the filter holds a name, only the triggers and categories it matches show, all open. A trigger
 * whose category the file does not list is logged when the triggers are read and not shown. */
static void Ed_TuiTree(void) {
    cstring_t const back = strrchr(ed.doc.path, '\\'), fore = strrchr(ed.doc.path, '/');
    bool const filter = Ed_TrigFilterBox();
    tui.rows = 0;
    Ed_TuiRow(0, 0, back > fore ? back + 1 : fore ? fore + 1 : ed.doc.path, ED_TRIG_ROOT, -1, 0);
    FOR_LOOP(c, ARRAY_COUNT(edt.t.categories)) {
        wtgCategory_t const *cat = &edt.t.categories[c];
        bool const shut = !filter && Ed_TuiIsShut(cat->id), all = !filter || Ed_TrigFilterMatch(cat->name);
        if (filter && !Ed_TuiCatShown(cat)) continue;
        Ed_TuiRow(0, edt.icons[shut ? TI_CATEGORY : TI_CATEGORY_OPEN], cat->name, ED_TRIG_CATEGORY + (int32_t)c, shut, cat->id);
        FOR_LOOP(i, shut ? 0 : ARRAY_COUNT(edt.t.triggers)) {
            wtgTrigger_t const *g = &edt.t.triggers[i];
            if (g->category != cat->id || (!all && !Ed_TrigFilterMatch(g->name))) continue;
            if (!g->enabled) Ed_TuiGrey(true);
            Ed_TuiRow(1, Ed_TuiTriggerIcon(g), g->name, (int32_t)i, -1, 0);
            if (!g->enabled) Ed_TuiGrey(false);
        }
    }
}

/* One item of the tree's menu; true when it was chosen and may be. */
static bool Ed_TuiItem(edTrigString_t text, bool can) {
    nk_layout_row_dynamic(ed.nk, (float)ed.lay[LAY_LABEL].height, 1);
    if (!can) Ed_Grey(true);
    bool const hit = nk_contextual_item_label(ed.nk, edt.text[text], NK_TEXT_LEFT);
    if (!can) Ed_Grey(false);
    return hit && can;
}

/* World Editor's menu of the trigger list, with Rename and Convert to Custom Text of its Edit menu. New Trigger and
 * Delete reallocate or shift the triggers g points into, so g is read only before the items and by the item that was
 * chosen (one a frame); the items after them read their flags from here and Find References the selection again
 * (they read g after New Trigger freed it).
 * TODO: Cut, Copy and Paste are not built. */
static void Ed_TuiMenu(void) {
    wtgTrigger_t *g = Ed_TrigSel();
    bool const row = g || Ed_TrigSelCategory(), trig = g && !g->comment, init = trig && !g->custom;
    float const h = (float)ed.lay[LAY_LABEL].height + ed.nk->style.window.spacing.y;
    if (!nk_contextual_begin(ed.nk, 0, nk_vec2(ED_TUI_MENU_W, 9 * h + 2 * ed.nk->style.window.padding.y), tui.tree)) return;
    Ed_EscapePopup();
    if (Ed_TuiItem(TS_CM_CATEGORY, true)) Ed_TrigNewCategory();
    if (Ed_TuiItem(TS_CM_TRIGGER, row)) Ed_TrigNewTrigger(false);
    if (Ed_TuiItem(TS_CM_COMMENT, row && edt.t.version >= WTG_TFT)) Ed_TrigNewTrigger(true);
    if (Ed_TuiItem(TS_RENAME, row)) Ed_TrigAskRename();
    if (Ed_TuiItem(TS_CM_DELETE, row)) Ed_TrigDelete();
    if (Ed_TuiItem(TS_CM_ENABLED, trig)) Ed_TrigToggle(&g->enabled);
    if (Ed_TuiItem(TS_CM_INIT_ON, init)) Ed_TrigToggle(&g->off);
    if (Ed_TuiItem(TS_TO_TEXT, Ed_TrigCanConvert())) Ed_TrigConvert();
    Ed_TrigRefsMenuItem(Ed_TrigSel());
    nk_contextual_end(ed.nk);
}

/* One row of a trigger's functions: indented, its icon, its text as wide as it is. */
static void Ed_TuiLine(uint32_t depth, uint32_t icon, cstring_t text) {
    struct nk_context *nk = ed.nk;
    tui.lines++;
    nk_layout_row_begin(nk, NK_STATIC, (float)ed.lay[LAY_LABEL].height, 3);
    nk_layout_row_push(nk, (float)depth * ED_TUI_ICON + 1), nk_spacing(nk, 1);
    nk_layout_row_push(nk, ED_TUI_ICON), Ed_TuiIcon(icon);
    nk_layout_row_push(nk, Ed_TextWidth(text) + 4 * nk->style.text.padding.x + 4), nk_label(nk, text, NK_TEXT_LEFT);
    nk_layout_row_end(nk);
}

/* A function in words, then the functions nested in it under their lists' names. A disabled one is grey. Top-level
 * functions (owner != NULL) draw as selectable rows that open the Function Editor on double-click (ed_trigfuncs.c). */
static void Ed_TuiFunc(wtgTrigger_t *owner, uint32_t idx, wtgFunc_t const *f, uint32_t depth) {
    static edTrigIcon_t const kinds[WTG_KINDS] = { TI_EVENT, TI_CONDITION, TI_ACTION, TI_ACTION };
    char text[ED_TUI_FUNC];
    edTuiSubs_t const *subs = ed_tui_subs;
    uint32_t const own = Ed_TrigFuncIcon(f);
    uint32_t const icon = own ? own : edt.icons[kinds[MIN(f->kind, WTG_KINDS - 1u)]];
    Ed_TrigFuncText(f, text, sizeof(text));
    if (!f->enabled) Ed_Grey(true);
    if (owner && (int32_t)idx == tui.want) tui.fat = tui.lines;
    if (owner) tui.lines++, Ed_TrigFuncsRow(owner, idx, depth, icon, text);
    else Ed_TuiLine(depth, icon, text);
    if (!f->enabled) Ed_Grey(false);
    if (!ARRAY_COUNT(f->subs)) return;
    while (subs->name && strcmp(subs->name, f->name)) subs++;
    FOR_LOOP(k, subs->count) {
        Ed_TuiLine(depth + 1, 0, edt.text[subs->groups[k]]);
        FOR_EACH_ARRAY(wtgFunc_t, s, f->subs) if (s->group == k) Ed_TuiFunc(NULL, 0, s, depth + 2);
    }
}

/* A trigger's events, conditions and actions under World Editor's three heads. */
static void Ed_TuiFuncs(wtgTrigger_t *g) {
    static edTrigString_t const heads[3] = { TS_EVENTS, TS_CONDITIONS, TS_ACTIONS };
    static edTrigIcon_t const icons[3] = { TI_EVENT, TI_CONDITION, TI_ACTION };
    FOR_LOOP(k, 3) {
        Ed_TuiLine(0, edt.icons[icons[k]], edt.text[heads[k]]);
        FOR_LOOP(i, ARRAY_COUNT(g->funcs)) if (g->funcs[i].kind == k) Ed_TuiFunc(g, i, &g->funcs[i], 1);
    }
}

/* A checkbox bound to one of a trigger's words; shown the other way round for "initially off". */
static void Ed_TuiCheck(edTrigString_t text, uint32_t *flag, bool invert) {
    nk_bool on = invert ? !*flag : *flag != 0;
    if (nk_checkbox_label(ed.nk, edt.text[text], &on)) Ed_TrigToggle(flag);
}

/* What the chosen row holds, in an area h pixels high: the map's custom script code under its comment (version 1 of
 * war3map.wct; a Reign of Chaos map has neither), or a trigger's switches, comment and functions. */
static void Ed_TuiPane(float h) {
    struct nk_context *nk = ed.nk;
    wtgTrigger_t *g = Ed_TrigSel();
    float const lab = (float)ed.lay[LAY_LABEL].height, gap = nk->style.window.spacing.y;
    float const row = nk->style.font->height + nk->style.edit.row_padding;
    float const note = ED_TUI_NOTE_ROWS * row + 2 * (nk->style.edit.padding.y + nk->style.edit.border);
    float const rest = h - 2 * (lab + gap) - note - gap;
    if (edt.sel == ED_TRIG_ROOT && edt.t.wct) {
        nk_layout_row_dynamic(nk, lab, 1), nk_label(nk, edt.text[TS_CODE_COMMENT], NK_TEXT_LEFT);
        Ed_TuiText(TF_NOTE, note, false);
        nk_layout_row_dynamic(nk, lab, 1), nk_label(nk, edt.text[TS_CODE_TEXT], NK_TEXT_LEFT);
        Ed_TuiText(TF_CODE, rest, true);
    }
    if (!g || g->comment) return;
    nk_layout_row_dynamic(nk, lab, 3);
    Ed_TuiCheck(TS_ENABLED, &g->enabled, false);
    if (g->custom) Ed_TuiCheck(TS_RUN_INIT, &g->runinit, false);
    else Ed_TuiCheck(TS_INIT_ON, &g->off, true);
    if (!g->custom && Ed_BlocksShown()) return Ed_BlocksDraw(g, h - lab - gap);
    nk_layout_row_dynamic(nk, lab, 1), nk_label(nk, edt.text[TS_COMMENT], NK_TEXT_LEFT);
    Ed_TuiText(TF_DESC, note, false);
    nk_layout_row_dynamic(nk, lab, 1), nk_label(nk, edt.text[TS_FUNCTIONS], NK_TEXT_LEFT);
    if (g->custom) return Ed_TuiText(TF_TEXT, rest - lab - gap, true);
    nk_layout_row_dynamic(nk, rest - lab - gap, 1);
    tui.funcs = nk_widget_bounds(nk);
    nk_flags const ro = ed.dialog != DLG_NONE || Edp_PaletteIsOpen() ? NK_WINDOW_ROM : 0;
    tui.lines = 0, tui.fat = UINT32_MAX, tui.want = Ed_TrigFuncsReveal();
    if (nk_group_begin(nk, "te_funcs", NK_WINDOW_BORDER | ro)) Ed_TuiFuncs(g), nk_group_end(nk);
    if (tui.fat != UINT32_MAX) Ed_TuiScroll("te_funcs", tui.fat, rest - lab - gap);
}

/* A toolbar button with its tooltip; true when clicked and it may be. */
static bool Ed_TuiTool(edTrigIcon_t icon, edTrigString_t tip, bool can) {
    struct nk_context *nk = ed.nk;
    struct nk_rect const b = nk_widget_bounds(nk);
    bool const hit = edt.icons[icon] ? nk_button_image(nk, nk_image_id((int)edt.icons[icon])) : nk_button_label(nk, "");
    if (nk_input_is_mouse_hovering_rect(&nk->input, b)) Ed_Tooltip(edt.text[tip]);
    return hit && can;
}

/* Group id scrolled so its row'th row stands a third down its h pixels (a row chosen from outside the list). */
void Ed_TuiScroll(cstring_t id, uint32_t row, float h) {
    float const y = (float)row * ((float)ed.lay[LAY_LABEL].height + ed.nk->style.window.spacing.y);
    nk_group_set_scroll(ed.nk, id, 0, (nk_uint)MAX(0.0f, y - h / 3));
}

/* The icons as the renderer's textures, once: a missing file is the renderer's placeholder, which it logs. */
static void Ed_TuiArt(void) {
    FOR_LOOP(i, TI_COUNT) edt.icons[i] = edt.art[i][0] ? Ed_ArtIcon(edt.art[i]) : 0;
    tui.art = true;
}

/* Delete deletes the chosen row and F2 renames it while the window is in front and no text is typed into; Escape
 * ends a rename without taking the name.
 * TODO: World Editor's own keys for the two are its code's; Delete is its Edit menu's, F2 Windows' for a tree. */
bool Ed_TrigShortcut(SDL_Event const *e) {
    SDL_Keycode const sym = e->key.keysym.sym;
    /* Escape while a row is renamed drops the name; any other Escape is the window's (ed_script.c closes it) */
    if (Ed_TrigShown() && ed.dialog == DLG_NONE && sym == SDLK_ESCAPE && tui.renaming) return tui.renaming = false, true;
    if (!Ed_TrigShown() || ed.dialog != DLG_NONE || Ed_TrigTyping() || e->key.keysym.mod & KMOD_CTRL) return false;
    if (sym == SDLK_DELETE) return Ed_TrigDelete(), true;
    if (sym == SDLK_F2) return Ed_TrigAskRename(), true;
    return false;
}

/* The window between the toolbar and the status bar, where the script window stands for a map without triggers. */
void Ed_TrigFrame(void) {
    struct nk_context *nk = ed.nk;
    struct nk_rect const r = Ed_WorkspaceCenterRect();
    nk_flags const flags = NK_WINDOW_BORDER | NK_WINDOW_TITLE | NK_WINDOW_CLOSABLE | NK_WINDOW_NO_SCROLLBAR | Ed_BarFlags();
    if (!Ed_TrigShown()) return;
    if (!tui.art || !edt.icons[TI_TRIGGER]) Ed_TuiArt();
    if (edt.focus) nk_window_set_focus(nk, "triggers"), edt.focus = false;
    /* Nuklear clears a text's active mark when it draws it: one the last frame left out (another row was chosen,
     * another map opened) would keep it and hold Delete and F2 back for good; while a modal dialog or the command
     * palette is up, clear it too and mark the child groups NK_WINDOW_ROM (NK_WINDOW_NO_INPUT on the parent window
     * skips Nuklear's overlap ROM check, so a click on a dialog over te_pane otherwise focused a trigger field). */
    bool const modal = ed.dialog != DLG_NONE || Edp_PaletteIsOpen();
    nk_flags const ro = modal ? NK_WINDOW_ROM : 0;
    FOR_LOOP(f, TF_COUNT) if (tui.init && (modal || !(tui.drawn & 1u << f))) tui.edit[f].active = 0;
    tui.drawn = 0;
    if (nk_begin_titled(nk, "triggers", edt.text[TS_TITLE], r, flags)) {
        struct nk_rect const area = nk_window_get_content_region(nk);
        float const gap = nk->style.window.spacing.y, h = area.h - ED_TUI_TOOL - 2 * gap;
        wtgTrigger_t *sel = Ed_TrigSel();
        bool const row = sel || Ed_TrigSelCategory();
        tui.hover = ED_TUI_NONE, tui.funcs = nk_rect(0, 0, 0, 0);
        float const t = ED_TUI_TOOL;
        nk_layout_row(nk, NK_STATIC, t, 10, (float[]){ t, t, t, t, t, t, t, 96, 68, 52 });
        if (Ed_TuiTool(TI_VARIABLES, TS_TIP_VARS, true)) Ed_TrigAskVariables();
        if (Ed_TuiTool(TI_NEW_CATEGORY, TS_TIP_CATEGORY, true)) Ed_TrigNewCategory();
        if (Ed_TuiTool(TI_NEW_TRIGGER, TS_TIP_TRIGGER, row)) Ed_TrigNewTrigger(false);
        if (Ed_TuiTool(TI_NEW_COMMENT, TS_TIP_COMMENT, row && edt.t.version >= WTG_TFT)) Ed_TrigNewTrigger(true);
        /* Inserting a trigger can move the entire array. Only borrow the current row after the creation buttons. */
        sel = Ed_TrigSel();
        bool const gui = sel && !sel->comment && !sel->custom;
        Ed_TrigFuncsToolbar(gui), Ed_BlocksToolbar(gui);
        nk_layout_row(nk, NK_DYNAMIC, h, 2, (float[]){ ED_TUI_TREE, 1.0f - ED_TUI_TREE });
        tui.tree = nk_widget_bounds(nk);
        if (nk_group_begin(nk, "te_tree", NK_WINDOW_BORDER | ro)) Ed_TuiTree(), nk_group_end(nk);
        if (tui.reveal) Ed_TuiScroll("te_tree", tui.at + 1, h), tui.reveal = false; /* + 1: the filter field's row */
        if (nk_group_begin(nk, "te_pane", NK_WINDOW_NO_SCROLLBAR | ro)) {
            Ed_TuiPane(h - 2 * nk->style.window.group_padding.y);
            nk_group_end(nk);
        }
        /* a row let go over another row moves there */
        if (nk_input_is_mouse_released(&nk->input, NK_BUTTON_LEFT)) {
            if (tui.press > ED_TRIG_ROOT && tui.hover > ED_TRIG_ROOT && tui.press != tui.hover && !tui.renaming) Ed_TrigMove(tui.press, tui.hover);
            tui.press = ED_TUI_NONE;
        }
        if (nk_input_is_mouse_click_in_rect(&nk->input, NK_BUTTON_RIGHT, tui.tree)) tui.menu = 1;
        else if (tui.funcs.w > 0 && nk_input_is_mouse_click_in_rect(&nk->input, NK_BUTTON_RIGHT, tui.funcs)) tui.menu = 2;
        if (tui.menu == 2 && tui.funcs.w > 0) Ed_TrigFuncsMenu(Ed_TrigSel(), tui.funcs);
        else Ed_TuiMenu();
    }
    nk_end(nk);
    if (nk_window_is_closed(nk, "triggers")) Ed_CmdCloseModule();
}

/* The Variables dialog (ed_trigvars.c) or Function editor dialog (ed_trigfuncs.c). */
void Ed_TrigDialog(void) {
    if (Ed_TrigCheckAsking()) Ed_TrigCheckDialog();
    else if (Ed_BlockDialog()) return;
    else if (Ed_TrigFuncsOpen()) Ed_TrigFuncsDialog();
    else Ed_TrigVarsDialog();
}
