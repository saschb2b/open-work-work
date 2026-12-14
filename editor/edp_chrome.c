/*
 * edp_chrome.c - segmented mode switcher, search-field trigger and toolbar separators (editor/edp_chrome.h).
 */
#include "editor/edp_chrome.h"
#include "editor/edp_elide.h"
#include "editor/edp_theme.h"
#include <string.h>

#define EDP_SEG_INSET 2.0f    // pixels; the well's margin around its raised active segment
#define EDP_SEARCH_GLASS 5.0f // pixels; the magnifier's lens radius in the search trigger
#define EDP_SEARCH_LEFT 26.0f // pixels; the hint's inset from the trigger's left edge, past the magnifier
#define EDP_CHIP_PAD 10.0f    // pixels; a key chip's width beyond its text
#define EDP_SEP_INSET 5.0f    // pixels; a toolbar separator's gap from the bar's top and bottom

static float Edp_LabelW(struct nk_context *nk, cstring_t s) {
    struct nk_user_font const *f = nk->style.font;
    return f->width(f->userdata, f->height, s, (int)strlen(s));
}

/* The segments with the row's spacing between them: a static row places its n-th widget n spacings in, from the
 * spacing of the moment, so the gaps stay the row's and the well spans them. */
float Edp_SegmentedWidth(struct nk_context *nk, cstring_t const *labels, uint32_t count) {
    float w = count ? (count - 1) * nk->style.window.spacing.x : 0.0f;
    FOR_LOOP(i, count) w += Edp_LabelW(nk, labels[i]) + EDP_SEG_PAD;
    return w;
}

/* The well is drawn once under all segments so the group reads as one control; the active segment is the raised
 * surface with the bright text, the others muted until pointed at. */
int Edp_Segmented(struct nk_context *nk, cstring_t const *labels, uint32_t count, int active) {
    edpTheme_t const *t = Edp_Theme();
    int hit = -1;
    nk_layout_row_push(nk, Edp_SegmentedWidth(nk, labels, count));
    struct nk_rect const well = nk_widget_bounds(nk);
    nk_fill_rect(nk_window_get_canvas(nk), well, EDP_RADIUS_SM + 1.0f, t->well);
    nk_stroke_rect(nk_window_get_canvas(nk), well, EDP_RADIUS_SM + 1.0f, 1.0f, t->border_subtle);
    nk_style_push_float(nk, &nk->style.button.border, 0.0f);
    nk_style_push_vec2(nk, &nk->style.button.padding, nk_vec2(0.0f, 0.0f));
    FOR_LOOP(i, count) {
        bool const on = (int)i == active;
        nk_layout_row_push(nk, Edp_LabelW(nk, labels[i]) + EDP_SEG_PAD);
        struct nk_rect const r = nk_widget_bounds(nk);
        float const in = EDP_SEG_INSET;
        struct nk_rect const lift = nk_rect(r.x + in, r.y + in, r.w - 2 * in, r.h - 2 * in);
        if (on) nk_fill_rect(nk_window_get_canvas(nk), lift, EDP_RADIUS_SM, t->raised_hover);
        nk_style_push_style_item(nk, &nk->style.button.normal, nk_style_item_color(nk_rgba(0, 0, 0, 0)));
        nk_style_push_style_item(nk, &nk->style.button.hover, nk_style_item_color(nk_rgba(0, 0, 0, 0)));
        nk_style_push_style_item(nk, &nk->style.button.active, nk_style_item_color(nk_rgba(0, 0, 0, 0)));
        nk_style_push_color(nk, &nk->style.button.text_normal, on ? t->text : t->text_muted);
        nk_style_push_color(nk, &nk->style.button.text_hover, t->text);
        if (nk_button_label(nk, labels[i])) hit = (int)i;
        nk_style_pop_color(nk), nk_style_pop_color(nk);
        nk_style_pop_style_item(nk), nk_style_pop_style_item(nk), nk_style_pop_style_item(nk);
    }
    nk_style_pop_vec2(nk), nk_style_pop_float(nk);
    return hit;
}

/* Drawn under a transparent button, so the button keeps Nuklear's own click and input-lock behaviour. */
float Edp_SearchTriggerMinWidth(struct nk_context *nk, cstring_t keys) {
    return EDP_SEARCH_LEFT + Edp_LabelW(nk, keys) + EDP_CHIP_PAD + 8.0f; /* Edp_SearchTrigger's hint width at 0 */
}

bool Edp_SearchTrigger(struct nk_context *nk, cstring_t hint, cstring_t keys) {
    edpTheme_t const *t = Edp_Theme();
    struct nk_command_buffer *cv = nk_window_get_canvas(nk);
    struct nk_rect const r = nk_widget_bounds(nk);
    struct nk_user_font const *f = nk->style.font;
    bool const hot = nk_input_is_mouse_hovering_rect(&nk->input, r);
    float const cy = r.y + r.h * 0.5f, cx = r.x + 12.0f, kw = Edp_LabelW(nk, keys) + EDP_CHIP_PAD;
    float const g = EDP_SEARCH_GLASS, ty = cy - f->height * 0.5f, hw = MAX(0.0f, r.w - EDP_SEARCH_LEFT - kw - 8.0f);
    struct nk_color const none = nk_rgba(0, 0, 0, 0);
    struct nk_rect const chip = nk_rect(r.x + r.w - kw - 4.0f, r.y + 4.0f, kw, r.h - 8.0f);
    nk_fill_rect(cv, r, EDP_RADIUS_SM + 1.0f, t->well);
    nk_stroke_rect(cv, r, EDP_RADIUS_SM + 1.0f, 1.0f, hot ? t->border : t->border_subtle);
    nk_stroke_circle(cv, nk_rect(cx - g, cy - g - 1.0f, 2 * g, 2 * g), 1.5f, t->text_muted);
    nk_stroke_line(cv, cx + 3.5f, cy + 2.5f, cx + 7.0f, cy + 6.0f, 1.5f, t->text_muted);
    char cut[256];
    cstring_t const shown = Edp_Elide(f, hint, hw, cut, sizeof(cut)); /* a field narrowed to its glass cuts its hint */
    nk_draw_text(cv, nk_rect(r.x + EDP_SEARCH_LEFT, ty, hw, f->height), shown, (int)strlen(shown), f, none, t->text_muted);
    nk_fill_rect(cv, chip, EDP_RADIUS_SM, t->raised);
    nk_draw_text(cv, nk_rect(chip.x + EDP_CHIP_PAD * 0.5f, ty, kw, f->height), keys, (int)strlen(keys), f, none, t->text_muted);
    nk_style_push_style_item(nk, &nk->style.button.normal, nk_style_item_color(nk_rgba(0, 0, 0, 0)));
    nk_style_push_style_item(nk, &nk->style.button.hover, nk_style_item_color(nk_rgba(0, 0, 0, 0)));
    nk_style_push_style_item(nk, &nk->style.button.active, nk_style_item_color(nk_rgba(0, 0, 0, 0)));
    nk_style_push_float(nk, &nk->style.button.border, 0.0f);
    bool const hit = nk_button_label(nk, "") != 0;
    nk_style_pop_float(nk), nk_style_pop_style_item(nk), nk_style_pop_style_item(nk), nk_style_pop_style_item(nk);
    return hit;
}

void Edp_ToolbarSeparator(struct nk_context *nk) {
    struct nk_rect r;
    if (nk_widget(&r, nk) == NK_WIDGET_INVALID) return;
    float const x = (float)(int)(r.x + r.w * 0.5f), h = MAX(0.0f, r.h - 2 * EDP_SEP_INSET);
    nk_fill_rect(nk_window_get_canvas(nk), nk_rect(x, r.y + EDP_SEP_INSET, 1.0f, h), 0.0f, Edp_Theme()->border);
}
