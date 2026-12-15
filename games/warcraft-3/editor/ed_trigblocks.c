/* The block view of the Trigger Editor. A rule is the selected trigger. Its sentences, clickable slots and
 * indented branches are drawn from the document each frame, never from a parallel graph. */
#include "ed_trigblocks.h"
#include "ed_trigfuncs.h"
#include "ed_ownstr.h"
#include "ed_names.h"
#include "ed_object.h"
#include "ed_fit.h"
#include <limits.h>
#include "editor/edp.h"
#include "games/warcraft-3/common/w3_jassgen_local.h"
#include "games/warcraft-3/common/w3_trigtext.h"

#define ED_BK_H 28.0f     // pixels; one sentence line with an inset 24-pixel button
#define ED_BK_STEP 16.0f  // pixels; indent under a parent block, one trigger icon wide
#define ED_BK_TOOLS 72.0f // pixels; room at the right for the three 24-pixel buttons

/* A sentence wraps between values. Continuation lines have no extra controls. */
typedef struct {
    float left, right, x;
    struct nk_color color;
    bool event, enabled;
} edBlockLine_t;

/* An edit that can invalidate the walk is applied once, after drawing the last row. */
typedef enum { BK_IDLE, BK_TOGGLE, BK_MOVE, BK_REMOVE } edBlockOp_t;

/* Drag indices are meaningful only within one lane and revision of one selected trigger. */
static struct {
    bool shown, read, dragging;
    int32_t sel, want;
    uint32_t gen, edits, from, to;
    edBlockList_t list;
    wtgFunc_t const *added;
    edBlockOp_t op;
    float width, scroll;
} bk;

char ed_block_text[TB_COUNT][ED_MAX_STRING];
static cstring_t const ed_bk_keys[TB_COUNT] = {
    [TB_NEW] = "OWWSTRING_BLOCK_NEW",
    [TB_BLOCKS] = "OWWSTRING_BLOCK_VIEW",
    [TB_LIST] = "OWWSTRING_BLOCK_LIST",
    [TB_WHEN] = "OWWSTRING_BLOCK_WHEN",
    [TB_ONLY] = "OWWSTRING_BLOCK_ONLY",
    [TB_THEN] = "OWWSTRING_BLOCK_THEN",
    [TB_START] = "OWWSTRING_BLOCK_START",
    [TB_CHECK] = "OWWSTRING_BLOCK_CHECK",
    [TB_ORDER] = "OWWSTRING_BLOCK_ORDER",
    [TB_EVENT] = "OWWSTRING_BLOCK_EVENT",
    [TB_CONDITION] = "OWWSTRING_BLOCK_CONDITION",
    [TB_ACTION] = "OWWSTRING_BLOCK_ACTION",
    [TB_TRY] = "OWWSTRING_BLOCK_TRY",
    [TB_WELCOME] = "OWWSTRING_BLOCK_WELCOME",
    [TB_DELAY] = "OWWSTRING_BLOCK_DELAY",
    [TB_GOLD] = "OWWSTRING_BLOCK_GOLD",
    [TB_MESSAGE] = "OWWSTRING_BLOCK_MESSAGE",
    [TB_CHOOSE] = "OWWSTRING_BLOCK_CHOOSE",
    [TB_VALUE] = "OWWSTRING_BLOCK_VALUE",
    [TB_OPTIONS] = "OWWSTRING_BLOCK_OPTIONS",
    [TB_NONE] = "OWWSTRING_BLOCK_NONE",
    [TB_NUMBER] = "OWWSTRING_BLOCK_NUMBER",
    [TB_TOGGLE] = "OWWSTRING_BLOCK_TOGGLE",
    [TB_MOVE] = "OWWSTRING_BLOCK_MOVE",
    [TB_UP] = "OWWSTRING_BLOCK_UP",
    [TB_DOWN] = "OWWSTRING_BLOCK_DOWN",
    [TB_REMOVE] = "OWWSTRING_BLOCK_REMOVE",
    [TB_VARIABLE] = "OWWSTRING_BLOCK_VARIABLE",
    [TB_INDEX] = "OWWSTRING_BLOCK_INDEX",
    [TB_FIRST] = "OWWSTRING_BLOCK_FIRST",
    [TB_HINT] = "OWWSTRING_BLOCK_HINT",
    [TB_MAP] = "OWWSTRING_BLOCK_MAP",
    [TB_AFTER] = "OWWSTRING_BLOCK_AFTER",
    [TB_EVERY] = "OWWSTRING_BLOCK_EVERY",
    [TB_ENTER] = "OWWSTRING_BLOCK_ENTER",
    [TB_UNIT] = "OWWSTRING_BLOCK_UNIT",
    [TB_CHAT] = "OWWSTRING_BLOCK_CHAT",
    [TB_OWNER] = "OWWSTRING_BLOCK_OWNER",
    [TB_KIND] = "OWWSTRING_BLOCK_KIND",
    [TB_COMPARE] = "OWWSTRING_BLOCK_COMPARE",
    [TB_SEND] = "OWWSTRING_BLOCK_SEND",
    [TB_WAIT] = "OWWSTRING_BLOCK_WAIT",
    [TB_GIVE] = "OWWSTRING_BLOCK_GIVE",
    [TB_CREATE] = "OWWSTRING_BLOCK_CREATE",
    [TB_IF] = "OWWSTRING_BLOCK_IF",
    [TB_LOOP] = "OWWSTRING_BLOCK_LOOP",
    [TB_PICK] = "OWWSTRING_BLOCK_PICK",
    [TB_LIMIT] = "OWWSTRING_BLOCK_LIMIT",
};

static edTrigString_t const ed_bk_branches[] = { TS_SUB_IF, TS_SUB_THEN, TS_SUB_ELSE };

void Ed_BlocksReset(void) { Ed_BlockDismiss(), memset(&bk, 0, sizeof(bk)); }
bool Ed_BlocksShown(void) { return bk.shown; }

/* Borrow the newly committed row only for the next layout of this revision. A row can wrap, so its
 * position is known only after laying out its siblings. */
void Ed_BlocksReveal(wtgFunc_t const *added) {
    bk.added = added, bk.edits = edt.edits, bk.dragging = false;
}

/* A map opens on its script header. New rule works there too, using the first category when none is selected. */
void Ed_BlocksToolbar(bool gui) {
    if (!bk.read) Ed_OwnStrings(ed_bk_keys, TB_COUNT, ed_block_text), bk.read = true;
    if (Edp_ButtonAccent(ed.nk, ed_block_text[TB_NEW])) {
        if (!ARRAY_COUNT(edt.t.categories)) Ed_TrigNewCategory();
        if (edt.sel == ED_TRIG_ROOT) Ed_TrigReveal(ED_TRIG_CATEGORY);
        Ed_TrigNewTrigger(false), Ed_TrigFilterReset(), Ed_TrigReveal(edt.sel);
        bk.shown = true, bk.dragging = false;
        gui = Ed_TrigSel() != NULL;
    }
    if (!gui) return;
    if (Edp_ButtonPill(ed.nk, ed_block_text[TB_BLOCKS], bk.shown)) bk.shown = true;
    if (Edp_ButtonPill(ed.nk, ed_block_text[TB_LIST], !bk.shown)) bk.shown = bk.dragging = false;
}

static struct nk_color Ed_BkTint(wtgKind_t kind) {
    edpTheme_t const *t = Edp_Theme();
    return kind == WTG_EVENT ? t->accent : kind == WTG_CONDITION ? t->warning : t->success;
}

/* Keep row backgrounds and branch rails inside the scrolling canvas. */
static struct nk_rect Ed_BkBand(float x, struct nk_color color) {
    struct nk_context *nk = ed.nk;
    struct nk_command_buffer *canvas = nk_window_get_canvas(nk);
    nk_layout_space_begin(nk, NK_STATIC, ED_BK_H, INT_MAX);
    struct nk_vec2 const pos = nk_layout_space_to_screen(nk, nk_vec2(x, 0));
    struct nk_rect const r = nk_rect(pos.x, pos.y, bk.width - x, ED_BK_H);
    nk_fill_rect(canvas, r, EDP_RADIUS_MD, Edp_ColorMix(Edp_Theme()->surface, color, 0.1f));
    nk_fill_rect(canvas, nk_rect(r.x, r.y + 2, 3, r.h - 4), 1, color);
    return r;
}

static bool Ed_BkHover(struct nk_rect r) {
    return ed.dialog == DLG_NONE && nk_input_is_mouse_hovering_rect(&ed.nk->input, ed.nk->current->layout->clip) &&
           nk_input_is_mouse_hovering_rect(&ed.nk->input, r);
}

/* Place the next phrase or socket. The first line reserves space for the row controls. */
static void Ed_BkPut(edBlockLine_t *line, float width) {
    if (line->x + width > line->right && (line->x > line->left || line->right < bk.width - 4)) {
        nk_layout_space_end(ed.nk);
        Ed_BkBand(line->left - 8, line->color);
        line->x = line->left, line->right = bk.width - 4;
    }
    float const w = MIN(width, line->right - line->x);
    Ed_Put(line->x, 2, w, ED_BK_H - 4);
    line->x += w + 3;
}

/* Use names from the palette for object codes, and the same words as the list for calls, presets and variables. */
static void Ed_BkValue(edBlockSlot_t slot, char *out, size_t size) {
    wtgParam_t const *p = Ed_BlockParam(slot);
    char type[ED_MAX_STRING];
    Ed_BlockType(slot, type);
    if (p->type == WTG_STRING && (!strcmp(type, "unitcode") || !strcmp(type, "itemcode")) && strlen(p->value) == 4) {
        uint32_t id;
        memcpy(&id, p->value, sizeof(id));
        edUnitObj_t const *o = Ed_UnitObjOf(id);
        if (o) return (void)snprintf(out, size, "%s", o->b.text);
    }
    if (p->type == WTG_STRING && !strcmp(type, "boolean")) {
        char name[ED_MAX_STRING];
        Ed_Resolve(Ed_Strings(), !strcmp(p->value, "true") ? "WESTRING_TRUE" : "WESTRING_FALSE", name);
        return (void)snprintf(out, size, "%s", name);
    }
    if (p->call) return Ed_TrigFuncText(p->call, out, size);
    wtgParam_t value = *p;
    value.array = 0;
    Ed_TrigParamText(&value, out, size);
}

static void Ed_BkWords(edBlockLine_t *line, wtgFunc_t *f);

/* A computed value reads inline, with the triangle replacing the whole expression. Its inputs are ordinary
 * buttons, so changing one never requires opening the parent function or rebuilding the other inputs. */
static void Ed_BkExpression(edBlockLine_t *line, edBlockSlot_t slot, cstring_t hint) {
    struct nk_context *nk = ed.nk;
    struct nk_style_button style = nk->style.button;
    style.padding = nk_vec2(5, 6), style.rounding = 2;
    Ed_BkPut(line, ED_BK_H - 4);
    if (Ed_BkHover(nk_widget_bounds(nk))) Ed_Tooltip(ed_block_text[TB_OPTIONS]);
    if (nk_button_symbol_styled(nk, &style, NK_SYMBOL_TRIANGLE_DOWN)) Ed_BlockEdit(slot, hint);
    Ed_BkPut(line, Ed_TextWidth("(") + 2), nk_label(nk, "(", NK_TEXT_LEFT);
    Ed_BkWords(line, Ed_BlockParam(slot)->call);
    Ed_BkPut(line, Ed_TextWidth(")") + 2), nk_label(nk, ")", NK_TEXT_LEFT);
}

/* Every input, including a nested function's and an array's index, has its own click target. */
static void Ed_BkSlot(edBlockLine_t *line, edBlockSlot_t slot, cstring_t hint) {
    struct nk_context *nk = ed.nk;
    wtgParam_t const *p = Ed_BlockParam(slot);
    if (p->call && ARRAY_COUNT(p->call->params)) return Ed_BkExpression(line, slot, hint);
    struct nk_style_button style = nk->style.button;
    bool const unset = p->type == WTG_UNSET;
    char text[512];
    if (unset) snprintf(text, sizeof(text), "%s %s", ed_block_text[TB_CHOOSE], hint);
    else Ed_BkValue(slot, text, sizeof(text));
    if (!text[0]) snprintf(text, sizeof(text), "%s", hint);
    style.normal = nk_style_item_color(Edp_Theme()->well);
    style.border_color = unset ? Edp_Theme()->warning : Edp_ColorMix(Edp_Theme()->border, line->color, 0.55f);
    style.border = 1, style.rounding = EDP_RADIUS_MD;
    /* Nuklear subtracts padding, border and corner radius on both sides before fitting glyphs. */
    float const w = Ed_TextWidth(text) + 2 * (style.padding.x + style.border + style.rounding) + 4;
    Ed_BkPut(line, w);
    struct nk_rect const r = nk_widget_bounds(nk);
    if (nk_button_label_styled(nk, &style, text)) Ed_BlockEdit(slot, hint);
    if (Ed_BkHover(r)) Ed_Tooltip(w > r.w ? text : hint);
    if (p->index) {
        Ed_BkPut(line, Ed_TextWidth("[") + 2), nk_label(nk, "[", NK_TEXT_LEFT);
        slot.index++;
        Ed_BkSlot(line, slot, ed_block_text[TB_INDEX]);
        Ed_BkPut(line, Ed_TextWidth("]") + 2), nk_label(nk, "]", NK_TEXT_LEFT);
    }
}

/* A missing or incomplete local translation still exposes every declared input. */
static void Ed_BkWords(edBlockLine_t *line, wtgFunc_t *f) {
    cstring_t pattern = W3_TrigPattern(&edt.words, f);
    uint32_t next = 0;
    w3TrigPart_t part;
    char text[ED_MAX_STRING];
    if (!pattern) {
        Ed_BkPut(line, Ed_TextWidth(f->name) + 4);
        nk_label(ed.nk, f->name, NK_TEXT_LEFT);
    }
    while (W3_TrigPart(&pattern, &part)) {
        while (part.len && *part.text == ' ') part.text++, part.len--;
        while (part.len && part.text[part.len - 1] == ' ') part.len--;
        snprintf(text, sizeof(text), "%.*s", (int)part.len, part.text);
        if (part.slot) {
            if (next < ARRAY_COUNT(f->params)) Ed_BkSlot(line, (edBlockSlot_t){ f, next++, 0, line->event }, text);
        } else if (*text) {
            float const w = Ed_TextWidth(text) + 4;
            Ed_BkPut(line, w);
            struct nk_rect const r = nk_widget_bounds(ed.nk);
            nk_label_colored(ed.nk, text, NK_TEXT_LEFT, line->enabled ? Edp_Theme()->text : Edp_Theme()->text_muted);
            if (w > r.w && Ed_BkHover(r)) Ed_Tooltip(text);
        }
    }
    while (next < ARRAY_COUNT(f->params)) {
        edBlockSlot_t const slot = { f, next++, 0, line->event };
        Ed_BlockType(slot, text), Ed_BkSlot(line, slot, text);
    }
}

/* Drag a block by its left grip, or use the arrow buttons for the same edit without a drag. */
static void Ed_BkGrip(edBlockList_t list, uint32_t at, struct nk_rect r) {
    struct nk_context *nk = ed.nk;
    struct nk_rect const grip = nk_rect(r.x + 3, r.y, 18, r.h);
    if (Ed_BkHover(grip)) {
        Ed_Tooltip(ed_block_text[TB_MOVE]);
        if (!(nk->current->layout->flags & NK_WINDOW_ROM) && nk_input_is_mouse_pressed(&nk->input, NK_BUTTON_LEFT))
            bk.dragging = true, bk.list = list, bk.from = at;
    }
    FOR_LOOP(y, 3) FOR_LOOP(x, 2)
        nk_fill_circle(nk_window_get_canvas(nk), nk_rect(grip.x + 5 + x * 4, grip.y + 8 + y * 5, 2, 2), Edp_Theme()->text_muted);
    if (!bk.dragging || bk.list.items != list.items || bk.list.group != list.group || bk.list.kind != list.kind) return;
    if (at == bk.from || !Ed_BkHover(r)) return;
    nk_stroke_rect(nk_window_get_canvas(nk), r, EDP_RADIUS_MD, 2, Edp_Theme()->accent);
    if (nk_input_is_mouse_released(&nk->input, NK_BUTTON_LEFT)) bk.op = BK_MOVE, bk.to = at;
}

static bool Ed_BkTool(uint32_t column, enum nk_symbol_type icon, edBlockText_t tip) {
    struct nk_style_button style = ed.nk->style.button;
    style.normal = nk_style_item_color(nk_rgba(0, 0, 0, 0)), style.border = 0;
    style.text_normal = Edp_Theme()->text_muted;
    style.padding = nk_vec2(4, 5), style.rounding = 2;
    if (tip == TB_REMOVE) style.text_hover = Edp_Theme()->danger;
    Ed_Put(bk.width - ED_BK_TOOLS + column * 24, 2, 23, ED_BK_H - 4);
    if (Ed_BkHover(nk_widget_bounds(ed.nk))) Ed_Tooltip(ed_block_text[tip]);
    return nk_button_symbol_styled(ed.nk, &style, icon);
}

/* Top-level rows can be interleaved in the file. Move to the next visible sibling of the same kind. */
static void Ed_BkTools(edBlockList_t list, uint32_t at, float left) {
    wtgFunc_t *f = &(*list.items)[at];
    nk_bool on = f->enabled != 0;
    Ed_Put(left + 20, 2, 20, ED_BK_H - 4);
    if (Ed_BkHover(nk_widget_bounds(ed.nk))) Ed_Tooltip(ed_block_text[TB_TOGGLE]);
    edBlockOp_t op = nk_checkbox_label(ed.nk, "", &on) ? BK_TOGGLE : BK_IDLE;
    FOR_LOOP(dir, 2) {
        int32_t const step = dir ? 1 : -1;
        for (int32_t j = (int32_t)at + step; j >= 0 && (uint32_t)j < *list.count; j += step) {
            wtgFunc_t const *s = &(*list.items)[j];
            if (s->kind != f->kind || s->group != f->group) continue;
            if (Ed_BkTool(dir, dir ? NK_SYMBOL_TRIANGLE_DOWN : NK_SYMBOL_TRIANGLE_UP, dir ? TB_DOWN : TB_UP))
                op = BK_MOVE, bk.to = (uint32_t)j;
            break;
        }
    }
    if (Ed_BkTool(2, NK_SYMBOL_X, TB_REMOVE)) op = BK_REMOVE;
    if (op != BK_IDLE && !bk.dragging) bk.op = op, bk.list = list, bk.from = at;
}

/* Every lane has its own add button, even before the first block exists. */
static void Ed_BkHead(edBlockList_t list, float x, cstring_t name, bool top) {
    struct nk_context *nk = ed.nk;
    cstring_t const add = ed_block_text[TB_EVENT + list.kind], hint = ed_block_text[TB_START + list.kind];
    float const button = Ed_TextWidth(add) + 24, right = bk.width - button;
    float const label = MIN(Ed_TextWidth(name) + 10, right - x - 26);
    nk_layout_space_begin(nk, NK_STATIC, ED_BK_H, 4);
    uint32_t const icon = edt.icons[TI_EVENT + list.kind];
    Ed_Put(x, 6, 16, 16);
    if (icon) nk_image(nk, nk_image_id((int)icon));
    else nk_spacing(nk, 1);
    Ed_Put(x + 21, 0, label, ED_BK_H), nk_label(nk, name, NK_TEXT_LEFT);
    if (top && x + label + 32 + Ed_TextWidth(hint) < right) {
        Ed_Put(x + label + 26, 0, right - x - label - 26, ED_BK_H);
        nk_label_colored(nk, hint, NK_TEXT_LEFT, Edp_Theme()->text_muted);
    }
    Ed_Put(right, 2, button, ED_BK_H - 4);
    if (nk_button_label(nk, add)) Ed_BlockPick(list);
    nk_layout_space_end(nk);
}

/* Only descend into executable lists. A plain function can retain inert children from a previous edit. */
static void Ed_BkLane(edBlockList_t list, uint32_t depth, cstring_t title) {
    float const x = MIN(depth * ED_BK_STEP, bk.width / 3);
    Ed_BkHead(list, x, title, !depth);
    FOR_LOOP(i, *list.count) {
        wtgFunc_t *f = &(*list.items)[i];
        if (f->kind != list.kind || f->group != list.group) continue;
        edBlockLine_t line = { x + 40, bk.width - ED_BK_TOOLS, x + 40, Ed_BkTint(list.kind), f->kind == WTG_EVENT, f->enabled };
        if (!f->enabled) line.color = Edp_Theme()->text_disabled;
        struct nk_rect const r = Ed_BkBand(x, line.color);
        Ed_BkGrip(list, i, r), Ed_BkTools(list, i, x);
        Ed_BkWords(&line, f), nk_layout_space_end(ed.nk);
        uint32_t const groups = edt.t.version >= WTG_TFT ? W3_JassGuiGroups(f) : 0;
        FOR_LOOP(k, groups) {
            bool const cond = f->kind == WTG_CONDITION || (groups == 3 && !k);
            edTrigString_t const label = groups == 3 ? ed_bk_branches[k] : cond ? TS_SUB_ANDOR : TS_SUB_LOOP;
            edBlockList_t const sub = { &f->subs, &ARRAY_COUNT(f->subs), k, cond ? WTG_CONDITION : WTG_ACTION };
            Ed_BkLane(sub, depth + 1, edt.text[label]);
        }
        /* Reveal a new block below the fold, including its inputs and empty branches. Keep visible rows still. */
        struct nk_panel const *panel = ed.nk->current->layout;
        float const bottom = panel->at_y - *panel->offset_y + ED_BK_H;
        if ((!depth && bk.want == (int32_t)i) || (bk.added == f && bottom > panel->clip.y + panel->clip.h))
            bk.scroll = r.y + *panel->offset_y - panel->bounds.y;
    }
}

static void Ed_BkExamples(wtgTrigger_t *g) {
    struct nk_context *nk = ed.nk;
    int count = 0;
    for (edBlockText_t i = TB_WELCOME; i <= TB_GOLD; i++) count += Ed_BlockExample(i);
    if (!count) return;
    bool const wide = bk.width > (count + 1) * 142;
    nk_layout_row_dynamic(nk, EDP_ROW_H, count + wide);
    if (wide) nk_label_colored(nk, ed_block_text[TB_TRY], NK_TEXT_LEFT, Edp_Theme()->text_muted);
    for (edBlockText_t i = TB_WELCOME; i <= TB_GOLD; i++)
        if (Ed_BlockExample(i) && nk_button_label(nk, ed_block_text[i])) Ed_BlockStart(g, i);
}

void Ed_BlocksDraw(wtgTrigger_t *g, float h) {
    struct nk_context *nk = ed.nk;
    nk_flags const ro = ed.dialog != DLG_NONE || Edp_PaletteIsOpen() ? NK_WINDOW_ROM : 0;
    if (bk.sel != edt.sel || bk.gen != edt.gen || bk.edits != edt.edits || ro) bk.dragging = false, bk.added = NULL;
    if (bk.sel != edt.sel) nk_group_set_scroll(nk, "te_blocks", 0, 0);
    bk.sel = edt.sel, bk.gen = edt.gen, bk.edits = edt.edits;
    bk.op = BK_IDLE, bk.want = Ed_TrigFuncsReveal(), bk.scroll = -1;
    nk_label_colored(nk, ed_block_text[TB_HINT], NK_TEXT_LEFT, Edp_Theme()->text_muted);
    nk_layout_row_dynamic(nk, h, 1);
    if (!nk_group_begin(nk, "te_blocks", NK_WINDOW_BORDER | ro)) return;
    bk.width = MAX(300.0f, nk_window_get_content_region(nk).w - nk->style.window.scrollbar_size.x);
    if (!ARRAY_COUNT(g->funcs)) Ed_BkExamples(g);
    FOR_LOOP(k, bk.gen == edt.gen ? 3 : 0) {
        edBlockList_t const list = { &g->funcs, &ARRAY_COUNT(g->funcs), 0, (wtgKind_t)k };
        Ed_BkLane(list, 0, ed_block_text[TB_WHEN + k]);
    }
    nk_group_end(nk);
    bk.added = NULL;
    if (bk.scroll >= 0) nk_group_set_scroll(nk, "te_blocks", 0, (nk_uint)MAX(0.0f, bk.scroll - h / 3));
    if (!nk_input_is_mouse_down(&nk->input, NK_BUTTON_LEFT)) bk.dragging = false;
    if (bk.op == BK_TOGGLE) Ed_TrigToggle(&(*bk.list.items)[bk.from].enabled);
    if (bk.op == BK_MOVE) Ed_BlockMove(bk.list, bk.from, bk.to);
    if (bk.op == BK_REMOVE) Ed_BlockRemove(bk.list, bk.from);
}
