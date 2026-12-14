/*
 * edp_ui.c - toast notification queue, accented pills and responsive modal dialog helpers (editor/edp_ui.h).
 */
#include "editor/edp_ui.h"
#include "editor/edp_theme.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define EDP_TOAST_W 340.0f    // pixels; toast card width
#define EDP_TOAST_H 32.0f     // pixels; single toast card height
#define EDP_TOAST_GAP 6.0f    // pixels; vertical gap between stacked toasts
#define EDP_TOAST_FADE_MS 500 // milliseconds; trailing alpha fade-out window
#define EDP_TOAST_ACT_W 440.0f // pixels; a toast with buttons: the melee warning and its first reason in two lines
#define EDP_TOAST_ACT_H 84.0f  // pixels; two wrapped message lines over the row of buttons, with the card's padding
#define EDP_TOAST_BTN_W 120.0f // pixels; one toast button: "What changes?" at the editor's font
#define EDP_TOAST_WIN "edp_toast_" /* a toast window's name before its id */
#define EDP_BTN_H 28.0f       // pixels; modal footer button height
#define EDP_BTN_W 88.0f       // pixels; modal footer button width

/* One toast of the queue (edp_toasts), oldest first. nacts 0 is a passive notice; hover holds a toast with buttons
 * on screen while the pointer is over it (set by the last draw). */
typedef struct {
    edpToastKind_t kind;
    char msg[EDP_TOAST_TEXT];
    char acts[EDP_TOAST_ACTS][EDP_TOAST_LABEL];
    uint32_t remaining_ms, id, nacts;
    edpToastFn_t fn;
    void *user;
    bool hover;
} edpToast_t;

static struct {
    edpToast_t items[EDP_MAX_TOASTS];
    uint32_t count, next; /* next: the last id given; ids are never reused, so a stale one dismisses nothing */
} edp_toasts;

void Edp_ToastInit(void) { memset(&edp_toasts, 0, sizeof(edp_toasts)); }
uint32_t Edp_ToastCount(void) { return edp_toasts.count; }
void Edp_Toast(edpToastKind_t kind, cstring_t msg) { Edp_ToastAction(&(edpToastAct_t){ .kind = kind, .msg = msg }); }

uint32_t Edp_ToastAction(edpToastAct_t const *t) {
    if (!t->msg || !*t->msg) return 0;
    if (edp_toasts.count == EDP_MAX_TOASTS) {
        memmove(&edp_toasts.items[0], &edp_toasts.items[1], (EDP_MAX_TOASTS - 1) * sizeof(*edp_toasts.items));
        edp_toasts.count--;
    }
    edpToast_t *it = &edp_toasts.items[edp_toasts.count++];
    *it = (edpToast_t){ .kind = t->kind, .id = ++edp_toasts.next, .fn = t->fn, .user = t->user };
    snprintf(it->msg, sizeof(it->msg), "%s", t->msg);
    while (it->nacts < EDP_TOAST_ACTS && t->acts[it->nacts]) snprintf(it->acts[it->nacts], EDP_TOAST_LABEL, "%s", t->acts[it->nacts]), it->nacts++;
    it->remaining_ms = it->nacts ? EDP_TOAST_ACT_MS : EDP_TOAST_MS;
    return it->id;
}

static int32_t Edp_ToastFind(uint32_t id) {
    FOR_LOOP(i, edp_toasts.count) if (id && edp_toasts.items[i].id == id) return (int32_t)i;
    return -1;
}

bool Edp_ToastShown(uint32_t id) { return Edp_ToastFind(id) >= 0; }

void Edp_ToastDismiss(uint32_t id) {
    int32_t const i = Edp_ToastFind(id);
    if (i < 0) return;
    memmove(&edp_toasts.items[i], &edp_toasts.items[i + 1], (edp_toasts.count - (uint32_t)i - 1) * sizeof(*edp_toasts.items));
    edp_toasts.count--;
}

void Edp_ToastTick(uint32_t msec) {
    uint32_t out = 0;
    FOR_LOOP(i, edp_toasts.count) {
        edpToast_t *it = &edp_toasts.items[i];
        if (it->nacts && it->hover) msec = 0; /* the pointer is on its buttons: it waits for the decision */
        if (it->remaining_ms <= msec) continue;
        it->remaining_ms -= msec;
        edp_toasts.items[out++] = *it;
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

/* A toast's buttons in a row from the right, the message's two wrapped lines above them: the index pressed, or -1. */
static int Edp_ToastButtons(struct nk_context *nk, edpToast_t const *it, uint8_t a) {
    int hit = -1;
    nk_layout_row_dynamic(nk, EDP_TOAST_ACT_H - EDP_BTN_H - 24.0f, 1);
    nk_label_colored_wrap(nk, it->msg, Edp_ColorAlpha(Edp_Theme()->text, a));
    nk_layout_row_begin(nk, NK_STATIC, EDP_BTN_H - 4.0f, (int)it->nacts + 1);
    nk_layout_row_push(nk, MAX(0.0f, nk_window_get_content_region_size(nk).x - it->nacts * (EDP_TOAST_BTN_W + nk->style.window.spacing.x)));
    nk_spacing(nk, 1);
    FOR_LOOP(b, it->nacts) {
        nk_layout_row_push(nk, EDP_TOAST_BTN_W);
        if (b + 1 == it->nacts ? Edp_ButtonAccent(nk, it->acts[b]) : nk_button_label(nk, it->acts[b])) hit = (int)b;
    }
    nk_layout_row_end(nk);
    return hit;
}

static bool Edp_ToastWindow(struct nk_window const *w) { return !strncmp(w->name_string, EDP_TOAST_WIN, sizeof(EDP_TOAST_WIN) - 1); }

/* Nuklear keeps one window on top (the last of its list), and each window made on top makes the one there before
 * read-only (nk_insert_window); the editor's dialogs rely on that to keep the typing from the window under them. The
 * toasts take the top, so the read-only flag lands on a toast instead of the window under the toasts:
 * - a window made over the toasts (a dialog) left the window under them typing along: it is made read-only here;
 * - with the toasts on top, a click on the window under them made it read-only (nk_begin's "activate window if
 *   clicked"), and once the toasts were gone it was on top, where Nuklear never activates a window by a click: a
 *   toast shown for a frame left the menu bar dead. The window with the focus takes input again, unless its own
 *   popup (an open menu) holds it;
 * - a window that closes with the focus hands it to the top window (nk_remove_window), a toast, so the keys went
 *   nowhere: the window under the toasts gets the focus a toast has without the pointer on it. */
static void Edp_ToastUnblock(struct nk_context *nk, bool keep) {
    struct nk_window *under = nk->end, *above = NULL;
    while (under && !Edp_ToastWindow(under)) above = under, under = under->prev;
    if (!under) return; /* no toast window */
    while (under && Edp_ToastWindow(under)) under = under->prev;
    if (!under) return; /* nothing under the toasts */
    if (above) { under->flags |= NK_WINDOW_ROM; return; }
    if (!keep && nk->active && Edp_ToastWindow(nk->active)) nk->active = under;
    if (nk->active == under && !under->popup.active) under->flags &= ~(nk_flags)NK_WINDOW_ROM;
}

/* The id of the toast with buttons a window shows, 0 for any other window: its name carries the id (Edp_ToastDraw). */
static uint32_t Edp_ToastAsks(struct nk_window const *w) {
    int32_t const at = Edp_ToastWindow(w) ? Edp_ToastFind((uint32_t)strtoul(w->name_string + sizeof(EDP_TOAST_WIN) - 1, NULL, 10)) : -1;
    return at >= 0 && edp_toasts.items[at].nacts ? edp_toasts.items[at].id : 0;
}

/* A window that came over a toast with buttons ends its question: a click on a pane puts the pane on top (nk_begin's
 * "activate window if clicked"), and the user went on working there. The toast had stayed under it, half hidden with
 * its buttons, until it timed out. Raising it back on top instead put it over the window being worked in, where it
 * took every click at its place (nk_begin looks for any window under the pointer, NK_WINDOW_NO_INPUT or not) and the
 * pointer on it paused it: the Trigger Editor's own controls went dead under the melee toast. Only windows begun this
 * frame count (seq): one that closed is freed at the frame's end. Toasts draw only with no dialog up. */
static void Edp_ToastCovered(struct nk_context *nk) {
    for (struct nk_window const *w = nk->begin; w; w = w->next) {
        uint32_t const id = Edp_ToastAsks(w);
        for (struct nk_window const *o = id ? w->next : NULL; o; o = o->next) {
            if (Edp_ToastWindow(o) || o->seq != nk->seq || o->flags & NK_WINDOW_HIDDEN)
                continue;
            if (NK_INTERSECT(w->bounds.x, w->bounds.y, w->bounds.w, w->bounds.h, o->bounds.x, o->bounds.y, o->bounds.w, o->bounds.h)) {
                Edp_ToastDismiss(id); /* its window, not begun again, is freed at the frame's end (nk_clear) */
                break;
            }
        }
    }
}

void Edp_ToastSettle(struct nk_context *nk) {
    bool keep = false;
    FOR_LOOP(i, edp_toasts.count) keep |= edp_toasts.items[i].hover;
    Edp_ToastUnblock(nk, keep);
}

void Edp_ToastDraw(struct nk_context *nk, float win_w, float win_h) {
    Edp_ToastCovered(nk);
    if (!edp_toasts.count) { Edp_ToastUnblock(nk, false); return; }
    edpTheme_t const *t = Edp_Theme();
    struct nk_window *prev_active = nk->active;
    float y = win_h - EDP_STATUS_H - 12.0f;
    bool keep = false;
    struct { uint32_t id, act; } press = { 0 };
    for (uint32_t i = edp_toasts.count; i-- > 0;) {
        edpToast_t *it = &edp_toasts.items[i];
        float const alpha_f = it->remaining_ms < EDP_TOAST_FADE_MS ? (float)it->remaining_ms / EDP_TOAST_FADE_MS : 1.0f;
        uint8_t const a = (uint8_t)(alpha_f * 245.0f);
        float const w = it->nacts ? EDP_TOAST_ACT_W : EDP_TOAST_W, h = it->nacts ? EDP_TOAST_ACT_H : EDP_TOAST_H;
        y -= h;
        struct nk_rect const r = nk_rect(win_w - w - 14.0f, y, w, h);
        char id[32];
        snprintf(id, sizeof(id), EDP_TOAST_WIN "%u", it->id); /* by id: a window keeps its toast when an older one goes */
        nk_style_push_style_item(nk, &nk->style.window.fixed_background, nk_style_item_color(Edp_ColorAlpha(t->surface_alt, a)));
        nk_style_push_color(nk, &nk->style.window.border_color, Edp_ColorAlpha(t->border, a));
        nk_style_push_float(nk, &nk->style.window.rounding, EDP_RADIUS_MD);
        /* a toast takes input only under the pointer: otherwise, a window over the others, it closed their menus */
        bool const live = it->nacts && nk_input_is_mouse_hovering_rect(&nk->input, r);
        if (nk_begin(nk, id, r, NK_WINDOW_BORDER | NK_WINDOW_NO_SCROLLBAR | (live ? 0 : NK_WINDOW_NO_INPUT))) {
            struct nk_command_buffer *cv = nk_window_get_canvas(nk);
            nk_fill_rect(cv, nk_rect(r.x + 1.0f, r.y + 4.0f, 3.0f, r.h - 8.0f), 1.5f, Edp_ColorAlpha(Edp_ToastStripe(it->kind), a));
            if (!it->nacts) nk_layout_row_dynamic(nk, EDP_TOAST_H - 12.0f, 1), nk_label_colored(nk, it->msg, NK_TEXT_LEFT, Edp_ColorAlpha(t->text, a));
            int const hit = it->nacts ? Edp_ToastButtons(nk, it, a) : -1;
            if (hit >= 0) press.id = it->id, press.act = (uint32_t)hit;
            it->hover = it->nacts && nk_input_is_mouse_hovering_rect(&nk->input, r);
            keep |= it->hover;
        }
        nk_end(nk);
        nk_style_pop_float(nk), nk_style_pop_color(nk), nk_style_pop_style_item(nk);
        y -= EDP_TOAST_GAP;
    }
    /* Passive toasts must never steal active-window focus from the editor pane or modal dialog; one with buttons
     * takes it while the pointer is on it, or its buttons would never see the click. */
    if (prev_active && !keep) nk->active = prev_active;
    Edp_ToastUnblock(nk, keep);
    int32_t const at = Edp_ToastFind(press.id);
    if (at < 0) return;
    edpToast_t const done = edp_toasts.items[at];
    Edp_ToastDismiss(press.id); /* pressed: its question is answered, and fn may raise another toast */
    if (done.fn) done.fn(press.act, done.user);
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
