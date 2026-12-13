/* Command Palette results. One widget per row keeps its chip, title and shortcut on the same click target. */
#include "editor/edp_cmd.h"
#include "editor/edp_theme.h"
#include <string.h>

#define EDP_CHIP_PAD 6.0f   // pixels of space at either end of a category badge
#define EDP_CHIP_ICON 14.0f // pixels reserved for a ten-pixel line icon and a gap before the category name
#define EDP_HIT_GAP 9.0f    // pixels between the badge column, result name and right-aligned detail

static float Edp_HitWidth(struct nk_user_font const *f, cstring_t s) {
    return f->width(f->userdata, f->height, s, (int)strlen(s));
}

/* Align titles to the widest chip actually present. Single-kind results need very little space. */
float Edp_PaletteColumn(struct nk_context *nk, edpPaletteHit_t const *hits, uint32_t count) {
    float width = 0;
    FOR_LOOP(i, count) width = MAX(width, Edp_HitWidth(nk->style.font, hits[i].category));
    return width + EDP_CHIP_ICON + 2 * EDP_CHIP_PAD;
}

/* Draw inside the badge at text scale. Nuklear's selectable symbols grow to fill the whole row. */
static void Edp_HitIcon(struct nk_command_buffer *cv, struct nk_vec2 p, edpPaletteIcon_t icon, struct nk_color c) {
    float const x = p.x, y = p.y;
    switch (icon) {
    case EDP_ICON_FIELD:
        for (int i = -1; i <= 1; i += 2) {
            float const at = y + i * 2.5f;
            nk_stroke_line(cv, x, at, x + 10, at, 1, c);
            nk_fill_circle(cv, nk_rect(x + 3 + i * 2, at - 2, 4, 4), c);
        }
        break;
    case EDP_ICON_POINT:
        nk_stroke_circle(cv, nk_rect(x, y - 5, 10, 10), 1, c);
        nk_fill_circle(cv, nk_rect(x + 3, y - 2, 4, 4), c);
        break;
    case EDP_ICON_OBJECT:
        nk_stroke_rect(cv, nk_rect(x, y - 5, 10, 10), 2, 1, c);
        break;
    case EDP_ICON_TEXT:
        FOR_LOOP(i, 3) nk_stroke_line(cv, x, y - 3 + 3 * i, x + (i == 2 ? 6 : 10), y - 3 + 3 * i, 1, c);
        break;
    case EDP_ICON_COMMAND:
        FOR_LOOP(i, 4) nk_fill_rect(cv, nk_rect(x + 6 * (i % 2), y - 5 + 6 * (i / 2), 4, 4), 1, c);
        break;
    }
}

/* The active tint spans the whole row so the eye can follow a label across to its id. */
bool Edp_PaletteRow(struct nk_context *nk, edpPaletteHit_t const *hit, bool active, float column) {
    nk_layout_row_dynamic(nk, EDP_ROW_H, 1);
    bool const hot = nk_widget_is_hovered(nk), pick = hot && nk_widget_is_mouse_clicked(nk, NK_BUTTON_LEFT);
    struct nk_rect r;
    if (nk_widget(&r, nk) == NK_WIDGET_INVALID) return false;
    edpTheme_t const *t = Edp_Theme();
    struct nk_command_buffer *cv = nk_window_get_canvas(nk);
    struct nk_user_font const *f = nk->style.font;
    struct nk_color const tint = hit->tint.a ? hit->tint : t->text_muted;
    struct nk_color const ink = Edp_ColorMix(tint, t->text, active ? 0.65f : 0.35f), clear = nk_rgba(0, 0, 0, 0);
    if (active || hot) nk_fill_rect(cv, r, EDP_RADIUS_SM, active ? t->accent_subtle : t->raised_hover);
    if (active) nk_fill_rect(cv, nk_rect(r.x, r.y + 3, 2, r.h - 6), 1, t->accent);
    float const mid = r.y + r.h / 2, y = mid - f->height / 2, x = r.x + EDP_HIT_GAP;
    float const width = MIN(column, r.w / 3), start = x + width + EDP_HIT_GAP;
    float const pad = EDP_CHIP_PAD + EDP_CHIP_ICON;
    float const badge = MIN(width, pad + Edp_HitWidth(f, hit->category) + EDP_CHIP_PAD);
    nk_fill_rect(cv, nk_rect(x, r.y + 3, badge, r.h - 6), EDP_RADIUS_SM, Edp_ColorAlpha(tint, 40));
    Edp_HitIcon(cv, nk_vec2(x + EDP_CHIP_PAD, mid), hit->icon, ink);
    struct nk_rect const chip = nk_rect(x + pad, y, MAX(0, badge - pad), f->height);
    nk_draw_text(cv, chip, hit->category, (int)strlen(hit->category), f, clear, ink);
    float const dw = MIN(r.w / 4, Edp_HitWidth(f, hit->detail) + 1), end = r.x + r.w - EDP_HIT_GAP - dw;
    struct nk_rect const label = nk_rect(start, y, MAX(0, end - EDP_HIT_GAP - start), f->height);
    nk_draw_text(cv, label, hit->label, (int)strlen(hit->label), f, clear, t->text);
    struct nk_rect const detail = nk_rect(end, y, dw, f->height);
    nk_draw_text(cv, detail, hit->detail, (int)strlen(hit->detail), f, clear, active ? t->text : t->text_muted);
    if (hot && Edp_HitWidth(f, hit->label) > label.w) nk_tooltip(nk, hit->label);
    return pick;
}
