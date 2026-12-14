/*
 * edp_inspect.c - Inspector property rows, search inputs, badges and virtualized list clipper (editor/edp_inspect.h).
 */
#include "editor/edp_inspect.h"
#include "editor/edp_elide.h"
#include "editor/edp_theme.h"
#include <stdio.h>
#include <string.h>

#define EDP_SECTION_H 24.0f // pixels; height of a collapsible inspector section header
#define EDP_SEP_H 6.0f      // pixels; vertical space occupied by a horizontal hairline divider
#define EDP_SECTION_TRI 4.0f // pixels; half the side of a section header's disclosure triangle
#define EDP_CLIP_PAD 2u     // extra rows drawn above and below the visible scroll window to avoid edge pop-in

/* A category header as Unreal's Details and Unity's Inspector draw one: a filled disclosure triangle, pointing down
 * while open, before the title, on the section surface across the panel. */
bool Edp_Section(struct nk_context *nk, cstring_t title, bool *open) {
    edpTheme_t const *t = Edp_Theme();
    char label[128];
    snprintf(label, sizeof(label), "     %s", title); /* room for the triangle drawn over the button's left end */
    nk_layout_row_dynamic(nk, EDP_SECTION_H, 1);
    struct nk_rect const r = nk_widget_bounds(nk);
    nk_style_push_style_item(nk, &nk->style.button.normal, nk_style_item_color(t->surface_alt));
    nk_style_push_style_item(nk, &nk->style.button.hover, nk_style_item_color(t->raised));
    nk_style_push_style_item(nk, &nk->style.button.active, nk_style_item_color(t->raised_active));
    nk_style_push_color(nk, &nk->style.button.text_normal, t->text);
    nk_style_push_color(nk, &nk->style.button.text_hover, t->text);
    nk_style_push_float(nk, &nk->style.button.border, 0.0f);
    nk_style_push_flags(nk, &nk->style.button.text_alignment, NK_TEXT_LEFT);
    if (nk_button_label(nk, label)) *open = !*open;
    struct nk_command_buffer *cv = nk_window_get_canvas(nk);
    float const x = r.x + 12.0f, y = r.y + r.h * 0.5f, s = EDP_SECTION_TRI, h = s * 0.5f, p = s * 0.6f;
    if (*open) nk_fill_triangle(cv, x - s, y - h, x + s, y - h, x, y + p, t->text_muted);
    else nk_fill_triangle(cv, x - h, y - s, x - h, y + s, x + p, y, t->text_muted);
    nk_style_pop_flags(nk), nk_style_pop_float(nk);
    nk_style_pop_color(nk), nk_style_pop_color(nk);
    nk_style_pop_style_item(nk), nk_style_pop_style_item(nk), nk_style_pop_style_item(nk);
    return *open;
}

void Edp_Separator(struct nk_context *nk) {
    struct nk_rect r;
    nk_layout_row_dynamic(nk, EDP_SEP_H, 1);
    if (nk_widget(&r, nk) != NK_WIDGET_INVALID) {
        float const mid = r.y + r.h * 0.5f;
        nk_stroke_line(nk_window_get_canvas(nk), r.x, mid, r.x + r.w, mid, 1.0f, Edp_Theme()->border_subtle);
    }
}

void Edp_PropStatic(struct nk_context *nk, cstring_t label, cstring_t value) {
    edpTheme_t const *t = Edp_Theme();
    nk_layout_row(nk, NK_DYNAMIC, EDP_ROW_H, 2, (float[]){ EDP_INSPECT_LABEL_W, EDP_INSPECT_VAL_W });
    /* a label or a value wider than its column ends in "..." (#1343) */
    Edp_LabelElided(nk, label, NK_TEXT_LEFT, t->text_muted);
    Edp_LabelElided(nk, value ? value : "", NK_TEXT_LEFT, t->text);
}

bool Edp_PropFloat(struct nk_context *nk, cstring_t label, float *val, float step, float min_v, float max_v) {
    float const before = *val;
    nk_layout_row(nk, NK_DYNAMIC, EDP_ROW_H, 2, (float[]){ EDP_INSPECT_LABEL_W, EDP_INSPECT_VAL_W });
    Edp_LabelElided(nk, label, NK_TEXT_LEFT, Edp_Theme()->text_muted);
    char id[96];
    snprintf(id, sizeof(id), "##%s", label);
    nk_property_float(nk, id, min_v, val, max_v, step, step * 0.25f);
    return *val != before;
}

bool Edp_PropInt(struct nk_context *nk, cstring_t label, int32_t *val, int32_t step, int32_t min_v, int32_t max_v) {
    int const before = (int)*val;
    int cur = before;
    nk_layout_row(nk, NK_DYNAMIC, EDP_ROW_H, 2, (float[]){ EDP_INSPECT_LABEL_W, EDP_INSPECT_VAL_W });
    Edp_LabelElided(nk, label, NK_TEXT_LEFT, Edp_Theme()->text_muted);
    char id[96];
    snprintf(id, sizeof(id), "##%s", label);
    nk_property_int(nk, id, (int)min_v, &cur, (int)max_v, (int)step, (float)MAX(1, step) * 0.25f);
    *val = (int32_t)cur;
    return cur != before;
}

bool Edp_PropBool(struct nk_context *nk, cstring_t label, bool *val) {
    nk_bool v = *val ? nk_true : nk_false;
    nk_layout_row(nk, NK_DYNAMIC, EDP_ROW_H, 2, (float[]){ EDP_INSPECT_LABEL_W, EDP_INSPECT_VAL_W });
    Edp_LabelElided(nk, label, NK_TEXT_LEFT, Edp_Theme()->text_muted);
    bool const hit = nk_checkbox_label(nk, "", &v) != 0;
    *val = v != 0;
    return hit;
}

bool Edp_PropText(struct nk_context *nk, cstring_t label, char *buf, int size) {
    nk_layout_row(nk, NK_DYNAMIC, EDP_ROW_H, 2, (float[]){ EDP_INSPECT_LABEL_W, EDP_INSPECT_VAL_W });
    Edp_LabelElided(nk, label, NK_TEXT_LEFT, Edp_Theme()->text_muted);
    nk_flags const fl = nk_edit_string_zero_terminated(nk, NK_EDIT_FIELD | NK_EDIT_SIG_ENTER, buf, size, NULL);
    return (fl & NK_EDIT_COMMITED) != 0;
}

bool Edp_PropCombo(struct nk_context *nk, cstring_t label, cstring_t const *items, int count, int *selected) {
    int const before = *selected;
    nk_layout_row(nk, NK_DYNAMIC, EDP_ROW_H, 2, (float[]){ EDP_INSPECT_LABEL_W, EDP_INSPECT_VAL_W });
    Edp_LabelElided(nk, label, NK_TEXT_LEFT, Edp_Theme()->text_muted);
    if (count > 0) *selected = nk_combo(nk, items, count, MAX(0, MIN(*selected, count - 1)), (int)EDP_ROW_H, nk_vec2(220, 200));
    return *selected != before;
}

bool Edp_PropColor(struct nk_context *nk, cstring_t label, uint8_t rgba[4]) {
    nk_layout_row(nk, NK_DYNAMIC, EDP_ROW_H, 2, (float[]){ EDP_INSPECT_LABEL_W, EDP_INSPECT_VAL_W });
    Edp_LabelElided(nk, label, NK_TEXT_LEFT, Edp_Theme()->text_muted);
    struct nk_color const cur = nk_rgba(rgba[0], rgba[1], rgba[2], 255);
    bool changed = false;
    if (nk_combo_begin_color(nk, cur, nk_vec2(200, 220))) {
        struct nk_colorf cf = nk_color_cf(cur);
        nk_layout_row_dynamic(nk, 120, 1);
        cf = nk_color_picker(nk, cf, NK_RGB);
        nk_layout_row_dynamic(nk, EDP_ROW_H, 1);
        cf.r = nk_propertyf(nk, "#R:", 0, cf.r, 1.0f, 0.01f, 0.005f);
        cf.g = nk_propertyf(nk, "#G:", 0, cf.g, 1.0f, 0.01f, 0.005f);
        cf.b = nk_propertyf(nk, "#B:", 0, cf.b, 1.0f, 0.01f, 0.005f);
        struct nk_color const next = nk_rgb_cf(cf);
        if (next.r != rgba[0] || next.g != rgba[1] || next.b != rgba[2])
            rgba[0] = next.r, rgba[1] = next.g, rgba[2] = next.b, changed = true;
        nk_combo_end(nk);
    }
    return changed;
}

bool Edp_SearchBox(struct nk_context *nk, char *buf, int size, cstring_t hint) {
    bool const has = buf[0] != '\0';
    nk_layout_row(nk, NK_DYNAMIC, EDP_ROW_H, 2, (float[]){ has ? 0.86f : 1.0f, has ? 0.14f : 0.0f });
    struct nk_rect const box = nk_widget_bounds(nk);
    nk_flags const fl = nk_edit_string_zero_terminated(nk, NK_EDIT_FIELD, buf, size, NULL);
    if (!has && hint && *hint && !(fl & NK_EDIT_ACTIVE)) {
        struct nk_rect const pad = nk_rect(box.x + 8.0f, box.y + 4.0f, box.w - 12.0f, box.h - 6.0f);
        nk_draw_text(nk_window_get_canvas(nk), pad, hint, (int)strlen(hint), nk->style.font, nk_rgba(0, 0, 0, 0),
                     Edp_Theme()->text_muted);
    }
    bool cleared = false;
    if (has && nk_button_label(nk, "x")) buf[0] = '\0', cleared = true;
    return cleared || (fl & NK_EDIT_COMMITED);
}

void Edp_Badge(struct nk_context *nk, cstring_t text, struct nk_color bg, struct nk_color fg) {
    struct nk_rect r;
    if (nk_widget(&r, nk) == NK_WIDGET_INVALID) return;
    struct nk_command_buffer *cv = nk_window_get_canvas(nk);
    nk_fill_rect(cv, r, EDP_RADIUS_SM, bg);
    nk_draw_text(cv, nk_rect(r.x + 6.0f, r.y + 3.0f, MAX(0.0f, r.w - 12.0f), MAX(0.0f, r.h - 4.0f)),
                 text, (int)strlen(text), nk->style.font, nk_rgba(0, 0, 0, 0), fg);
}

edpListClip_t Edp_ListClipCompute(uint32_t total, float row_h, float scroll_y, float view_h) {
    edpListClip_t c = { .total = total, .row_h = MAX(1.0f, row_h) };
    if (!total || view_h <= 0.0f) return c;
    int32_t const raw_first = (int32_t)(scroll_y / c.row_h) - (int32_t)EDP_CLIP_PAD;
    uint32_t const vis = (uint32_t)(view_h / c.row_h) + 2 * EDP_CLIP_PAD + 2;
    c.first = raw_first > 0 ? MIN((uint32_t)raw_first, total) : 0;
    c.last = MIN(total, c.first + vis);
    return c;
}
