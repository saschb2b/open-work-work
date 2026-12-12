/*
 * edp_ui.c - toast notification queue, accented pills and responsive modal dialog helpers (editor/edp_ui.h).
 */
#include "editor/edp_ui.h"
#include "editor/edp_theme.h"
#include <stdio.h>
#include <string.h>

#define EDP_TOAST_W 340.0f    // pixels; toast card width
#define EDP_TOAST_H 32.0f     // pixels; single toast card height
#define EDP_TOAST_GAP 6.0f    // pixels; vertical gap between stacked toasts
#define EDP_TOAST_FADE_MS 500 // milliseconds; trailing alpha fade-out window
#define EDP_BTN_H 28.0f       // pixels; modal footer button height
#define EDP_BTN_W 88.0f       // pixels; modal footer button width

typedef struct {
    edpToastKind_t kind;
    char msg[EDP_TOAST_TEXT];
    uint32_t remaining_ms;
} edpToast_t;

static struct {
    edpToast_t items[EDP_MAX_TOASTS];
    uint32_t count;
} edp_toasts;

void Edp_ToastInit(void) { memset(&edp_toasts, 0, sizeof(edp_toasts)); }
uint32_t Edp_ToastCount(void) { return edp_toasts.count; }

void Edp_Toast(edpToastKind_t kind, cstring_t msg) {
    if (!msg || !*msg) return;
    if (edp_toasts.count == EDP_MAX_TOASTS) {
        memmove(&edp_toasts.items[0], &edp_toasts.items[1], (EDP_MAX_TOASTS - 1) * sizeof(*edp_toasts.items));
        edp_toasts.count--;
    }
    edpToast_t *it = &edp_toasts.items[edp_toasts.count++];
    it->kind = kind, it->remaining_ms = EDP_TOAST_MS;
    snprintf(it->msg, sizeof(it->msg), "%s", msg);
}

void Edp_ToastTick(uint32_t msec) {
    uint32_t out = 0;
    FOR_LOOP(i, edp_toasts.count) {
        if (edp_toasts.items[i].remaining_ms <= msec) continue;
        edp_toasts.items[i].remaining_ms -= msec;
        edp_toasts.items[out++] = edp_toasts.items[i];
    }
    edp_toasts.count = out;
}

static struct nk_color Edp_ToastStripe(edpToastKind_t kind) {
    edpTheme_t const *t = Edp_Theme();
    if (kind == EDP_TOAST_SUCCESS) return t->success;
    if (kind == EDP_TOAST_WARNING) return t->warning;
    if (kind == EDP_TOAST_ERROR) return t->danger;
    return t->accent;
}

void Edp_ToastDraw(struct nk_context *nk, float win_w, float win_h) {
    if (!edp_toasts.count) return;
    edpTheme_t const *t = Edp_Theme();
    struct nk_window *prev_active = nk->active;
    float y = win_h - EDP_STATUS_H - 12.0f;
    for (uint32_t i = edp_toasts.count; i-- > 0;) {
        edpToast_t const *it = &edp_toasts.items[i];
        float const alpha_f = it->remaining_ms < EDP_TOAST_FADE_MS ? (float)it->remaining_ms / EDP_TOAST_FADE_MS : 1.0f;
        uint8_t const a = (uint8_t)(alpha_f * 245.0f);
        y -= EDP_TOAST_H;
        struct nk_rect const r = nk_rect(win_w - EDP_TOAST_W - 14.0f, y, EDP_TOAST_W, EDP_TOAST_H);
        char id[32];
        snprintf(id, sizeof(id), "edp_toast_%u", i);
        nk_style_push_style_item(nk, &nk->style.window.fixed_background, nk_style_item_color(Edp_ColorAlpha(t->surface_alt, a)));
        nk_style_push_color(nk, &nk->style.window.border_color, Edp_ColorAlpha(t->border, a));
        nk_style_push_float(nk, &nk->style.window.rounding, EDP_RADIUS_MD);
        if (nk_begin(nk, id, r, NK_WINDOW_BORDER | NK_WINDOW_NO_SCROLLBAR | NK_WINDOW_NO_INPUT)) {
            struct nk_command_buffer *cv = nk_window_get_canvas(nk);
            nk_fill_rect(cv, nk_rect(r.x + 1.0f, r.y + 4.0f, 3.0f, r.h - 8.0f), 1.5f, Edp_ColorAlpha(Edp_ToastStripe(it->kind), a));
            nk_layout_row_dynamic(nk, EDP_TOAST_H - 12.0f, 1);
            nk_label_colored(nk, it->msg, NK_TEXT_LEFT, Edp_ColorAlpha(t->text, a));
        }
        nk_end(nk);
        nk_style_pop_float(nk), nk_style_pop_color(nk), nk_style_pop_style_item(nk);
        y -= EDP_TOAST_GAP;
    }
    /* Passive toasts must never steal active-window focus from the editor pane or modal dialog. */
    if (prev_active) nk->active = prev_active;
}

bool Edp_ButtonAccent(struct nk_context *nk, cstring_t label) {
    edpTheme_t const *t = Edp_Theme();
    nk_style_push_style_item(nk, &nk->style.button.normal, nk_style_item_color(t->accent));
    nk_style_push_style_item(nk, &nk->style.button.hover, nk_style_item_color(t->accent_hover));
    nk_style_push_style_item(nk, &nk->style.button.active, nk_style_item_color(t->accent));
    nk_style_push_color(nk, &nk->style.button.text_normal, nk_rgb(255, 255, 255));
    nk_style_push_color(nk, &nk->style.button.text_hover, nk_rgb(255, 255, 255));
    nk_style_push_color(nk, &nk->style.button.text_active, nk_rgb(255, 255, 255));
    nk_style_push_color(nk, &nk->style.button.border_color, t->accent_hover);
    bool const hit = nk_button_label(nk, label) != 0;
    nk_style_pop_color(nk), nk_style_pop_color(nk), nk_style_pop_color(nk), nk_style_pop_color(nk);
    nk_style_pop_style_item(nk), nk_style_pop_style_item(nk), nk_style_pop_style_item(nk);
    return hit;
}

bool Edp_ButtonPill(struct nk_context *nk, cstring_t label, bool active) {
    edpTheme_t const *t = Edp_Theme();
    nk_style_push_style_item(nk, &nk->style.button.normal, nk_style_item_color(active ? t->accent_subtle : nk_rgba(0, 0, 0, 0)));
    nk_style_push_style_item(nk, &nk->style.button.hover, nk_style_item_color(active ? t->accent_subtle : t->raised));
    nk_style_push_color(nk, &nk->style.button.text_normal, active ? t->text : t->text_muted);
    nk_style_push_color(nk, &nk->style.button.text_hover, t->text);
    nk_style_push_color(nk, &nk->style.button.border_color, active ? t->accent : nk_rgba(0, 0, 0, 0));
    bool const hit = nk_button_label(nk, label) != 0;
    nk_style_pop_color(nk), nk_style_pop_color(nk), nk_style_pop_color(nk);
    nk_style_pop_style_item(nk), nk_style_pop_style_item(nk);
    return hit;
}

bool Edp_ModalBegin(struct nk_context *nk, cstring_t id, cstring_t title, float w, float h, float win_w, float win_h) {
    edpTheme_t const *t = Edp_Theme();
    float const mw = MIN(w, MAX(240.0f, win_w - 40.0f)), mh = MIN(h, MAX(140.0f, win_h - 40.0f));
    struct nk_rect const r = nk_rect((win_w - mw) * 0.5f, (win_h - mh) * 0.5f, mw, mh);
    nk_style_push_style_item(nk, &nk->style.window.fixed_background, nk_style_item_color(t->surface));
    nk_style_push_color(nk, &nk->style.window.border_color, t->border);
    nk_style_push_float(nk, &nk->style.window.rounding, EDP_RADIUS_MD); /* a floating card, unlike the docks */
    bool const shown = nk_begin_titled(nk, id, title, r, NK_WINDOW_BORDER | NK_WINDOW_TITLE | NK_WINDOW_NO_SCROLLBAR) != 0;
    nk_window_set_focus(nk, id);
    return shown;
}

void Edp_ModalEnd(struct nk_context *nk) {
    nk_end(nk);
    nk_style_pop_float(nk), nk_style_pop_color(nk), nk_style_pop_style_item(nk);
}

int Edp_ModalButtons(struct nk_context *nk, cstring_t const *labels, uint32_t count) {
    if (!count) return -1;
    int hit = -1;
    float const avail = nk_window_get_content_region_size(nk).x;
    float const sp = nk->style.window.spacing.x;
    float const total_w = count * EDP_BTN_W + (count - 1) * sp;
    nk_layout_row_begin(nk, NK_STATIC, EDP_BTN_H, (int)count + 1);
    nk_layout_row_push(nk, MAX(0.0f, avail - total_w));
    nk_spacing(nk, 1);
    FOR_LOOP(i, count) {
        nk_layout_row_push(nk, EDP_BTN_W);
        if (i == 0 ? Edp_ButtonAccent(nk, labels[i]) : nk_button_label(nk, labels[i])) hit = (int)i;
    }
    nk_layout_row_end(nk);
    return hit;
}
