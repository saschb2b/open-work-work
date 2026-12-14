/*
 * edp_field.c - the Inspector's header, swatch drop-down and number with a Default toggle (editor/edp_field.h).
 */
#include "editor/edp_field.h"
#include "editor/edp_elide.h"
#include "editor/edp_inspect.h"
#include "editor/edp_theme.h"
#include <stdio.h>
#include <string.h>

#define EDP_HEADER_GAP 8.0f   // pixels; between the header's icon and its texts
#define EDP_VALUE_MIN 48.0f   // pixels; a number's field at least beside its label, else it goes under the label
#define EDP_COMBO_CHROME 2.5f // row heights; a combo's symbol, its arrow button and their padding around the text

/* The label and value columns. nk_layout_row keeps the pointer for the row's widgets, so the ratios live here and not
 * in a compound literal of Edp_FieldLabel, which died with its call: the value's widget was then placed from a dead
 * stack slot, off the window, and the owner drop-down drew nothing. */
static float const edp_columns[2] = { EDP_INSPECT_LABEL_W, EDP_INSPECT_VAL_W };

/* The width the theme's font draws text at. */
static float Edp_TextW(struct nk_context *nk, cstring_t text) {
    struct nk_user_font const *f = nk->style.font;
    return f->width(f->userdata, f->height, text, (int)strlen(text));
}

/* A row's label: beside its value in the label column, or above it on a row of its own when the value needs more than
 * the value column gives (a narrow dock), so the value stays whole instead of clipped; the caller lays out the
 * value's row then. */
static void Edp_FieldLabel(struct nk_context *nk, cstring_t label, bool stack) {
    if (stack) nk_layout_row_dynamic(nk, EDP_ROW_H, 1);
    else nk_layout_row(nk, NK_DYNAMIC, EDP_ROW_H, 2, edp_columns);
    Edp_LabelElided(nk, label, NK_TEXT_LEFT, Edp_Theme()->text_muted);
}

/* The object's icon at the left, two rows high, its name over a muted line beside it; without an icon the texts take
 * the row from its left edge. */
void Edp_InspectHeader(struct nk_context *nk, edpHeader_t const *h) {
    edpTheme_t const *t = Edp_Theme();
    float const w = nk_window_get_content_region(nk).w, s = EDP_HEADER_ICON, x = h->image ? s + EDP_HEADER_GAP : 0;
    nk_layout_space_begin(nk, NK_STATIC, s, 3);
    if (h->image) nk_layout_space_push(nk, nk_rect(0, 0, s, s)), nk_image(nk, nk_image_id(h->image));
    nk_layout_space_push(nk, nk_rect(x, 0, MAX(0.0f, w - x), s * 0.5f));
    nk_label_colored(nk, h->title ? h->title : "", NK_TEXT_LEFT, t->text);
    nk_layout_space_push(nk, nk_rect(x, s * 0.5f, MAX(0.0f, w - x), s * 0.5f));
    nk_label_colored(nk, h->sub ? h->sub : "", NK_TEXT_LEFT, t->text_muted);
    nk_layout_space_end(nk);
}

/* One entry of the open drop-down: its swatch, then its text as a combo item. True when it was picked. */
static bool Edp_SwatchItem(struct nk_context *nk, cstring_t text, struct nk_color color, float w) {
    struct nk_rect r;
    nk_layout_row_begin(nk, NK_STATIC, EDP_ROW_H, 2);
    nk_layout_row_push(nk, EDP_SWATCH + EDP_HEADER_GAP);
    if (nk_widget(&r, nk) != NK_WIDGET_INVALID) {
        struct nk_rect const sw = nk_rect(r.x + 2.0f, r.y + (r.h - EDP_SWATCH) * 0.5f, EDP_SWATCH, EDP_SWATCH);
        nk_fill_rect(nk_window_get_canvas(nk), sw, EDP_RADIUS_SM * 0.5f, color);
    }
    nk_layout_row_push(nk, MAX(40.0f, w - EDP_SWATCH - 3 * EDP_HEADER_GAP));
    bool const hit = nk_combo_item_label(nk, text, NK_TEXT_LEFT);
    nk_layout_row_end(nk);
    return hit;
}

/* The closed drop-down shows the chosen entry with its swatch as the combo's symbol, in the entry's colour; the open
 * one lists every entry with its own. */
bool Edp_PropSwatches(struct nk_context *nk, edpSwatches_t const *c, int *selected) {
    int const before = *selected, cur = MAX(0, MIN(*selected, c->count - 1));
    float const w = nk_window_get_content_region(nk).w, chrome = EDP_COMBO_CHROME * EDP_ROW_H;
    float wide = 0;
    FOR_LOOP(i, (uint32_t)MAX(c->count, 0)) wide = MAX(wide, Edp_TextW(nk, c->items[i]) + chrome);
    bool const stack = c->count > 0 && Edp_TextW(nk, c->items[cur]) + chrome > w * EDP_INSPECT_VAL_W;
    Edp_FieldLabel(nk, c->label, stack);
    if (c->count <= 0) return nk_spacing(nk, 1), false;
    if (stack) nk_layout_row_dynamic(nk, EDP_ROW_H, 1);
    struct nk_rect const box = nk_widget_bounds(nk);
    struct nk_vec2 const size = nk_vec2(MAX(box.w, wide), EDP_SWATCH_POPUP_H);
    nk_style_push_color(nk, &nk->style.combo.symbol_normal, c->colors[cur]);
    nk_style_push_color(nk, &nk->style.combo.symbol_hover, c->colors[cur]);
    nk_style_push_color(nk, &nk->style.combo.symbol_active, c->colors[cur]);
    if (c->locked) nk_widget_disable_begin(nk);
    bool const open = nk_combo_begin_symbol_label(nk, c->items[cur], NK_SYMBOL_RECT_SOLID, size);
    if (c->locked) nk_widget_disable_end(nk);
    nk_style_pop_color(nk), nk_style_pop_color(nk), nk_style_pop_color(nk);
    if (!open) return false;
    FOR_LOOP(i, (uint32_t)c->count) if (Edp_SwatchItem(nk, c->items[i], c->colors[i], size.x)) *selected = (int)i;
    nk_combo_end(nk);
    return *selected != before;
}

/* While the default holds the value is shown muted and cannot be dragged; the toggle off makes it a stored value,
 * starting from the default's. The toggle takes its text's width after the value; a value left narrower than
 * EDP_VALUE_MIN puts value and toggle on a row of their own under the label. */
bool Edp_PropIntDefault(struct nk_context *nk, edpIntDefault_t const *f, int32_t *val, bool *def) {
    edpTheme_t const *t = Edp_Theme();
    int cur = (int)*val;
    nk_bool on = *def;
    char text[96];
    float const w = nk_window_get_content_region(nk).w, gap = nk->style.window.spacing.x;
    float const tog = Edp_TextW(nk, f->toggle) + EDP_ROW_H + gap, beside = w * EDP_INSPECT_VAL_W - tog - gap;
    bool const stack = beside < EDP_VALUE_MIN;
    if (stack) Edp_FieldLabel(nk, f->label, true);
    nk_layout_row_begin(nk, NK_STATIC, EDP_ROW_H, stack ? 2 : 3);
    if (!stack)
        nk_layout_row_push(nk, w * EDP_INSPECT_LABEL_W - gap), nk_label_colored(nk, f->label, NK_TEXT_LEFT, t->text_muted);
    nk_layout_row_push(nk, MAX(EDP_VALUE_MIN, stack ? w - tog - gap : beside));
    float const drag = (float)MAX(1, f->step) * 0.25f;
    if (on) snprintf(text, sizeof(text), "%d", cur), nk_label_colored(nk, text, NK_TEXT_LEFT, t->text_muted);
    else snprintf(text, sizeof(text), "##%s", f->label), nk_property_int(nk, text, f->min, &cur, f->max, f->step, drag);
    nk_layout_row_push(nk, tog);
    bool const flip = nk_checkbox_label(nk, f->toggle, &on) != 0, moved = cur != (int)*val;
    nk_layout_row_end(nk);
    *val = (int32_t)cur, *def = on != 0;
    return flip || moved;
}
