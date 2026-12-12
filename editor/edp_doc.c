/*
 * edp_doc.c - multi-tab document strip management and rendering (editor/edp_doc.h).
 */
#include "editor/edp_doc.h"
#include "editor/edp_theme.h"
#include <stdio.h>
#include <string.h>

#define EDP_DOC_TAB_PAD 26.0f // pixels; horizontal padding inside each document tab beside its title
#define EDP_DOC_CLOSE_W 18.0f // pixels; width of the per-tab close button
#define EDP_DOC_PLUS_W 26.0f  // pixels; width of the '+' new document button at the end of the strip
#define EDP_DOC_TOP 4.0f      // pixels; chrome above the tabs, which reach the strip's bottom to join the toolbar

void Edp_DocsInit(edpDocMgr_t *m, edpDocCallbacks_t const *cb) {
    memset(m, 0, sizeof(*m));
    m->active = -1, m->next_id = 1;
    if (cb) m->cb = *cb;
}

void Edp_DocsShutdown(edpDocMgr_t *m) { memset(m, 0, sizeof(*m)), m->active = -1; }

int32_t Edp_DocsFind(edpDocMgr_t const *m, uint32_t id) {
    FOR_LOOP(i, m->count) if (m->tabs[i].id == id) return (int32_t)i;
    return -1;
}

int32_t Edp_DocsFindPath(edpDocMgr_t const *m, cstring_t path) {
    if (!path || !*path) return -1;
    FOR_LOOP(i, m->count) if (!strcasecmp(m->tabs[i].path, path)) return (int32_t)i;
    return -1;
}

edpDocTab_t *Edp_DocsActive(edpDocMgr_t *m) {
    return m->active >= 0 && (uint32_t)m->active < m->count ? &m->tabs[m->active] : NULL;
}

bool Edp_DocsActivate(edpDocMgr_t *m, uint32_t id) {
    int32_t const idx = Edp_DocsFind(m, id);
    if (idx < 0) return false;
    if (idx == m->active) return true;
    if (m->active >= 0 && (uint32_t)m->active < m->count && m->cb.on_deactivate)
        m->cb.on_deactivate(m->tabs[m->active].id, m->tabs[m->active].user);
    m->active = idx;
    if (m->cb.on_activate) m->cb.on_activate(m->tabs[idx].id, m->tabs[idx].user);
    return true;
}

uint32_t Edp_DocsAdd(edpDocMgr_t *m, cstring_t title, cstring_t path, void *user, bool activate) {
    if (m->count >= EDP_MAX_DOCS) return 0;
    uint32_t const id = m->next_id++;
    edpDocTab_t *tab = &m->tabs[m->count++];
    memset(tab, 0, sizeof(*tab));
    tab->id = id, tab->user = user;
    snprintf(tab->title, sizeof(tab->title), "%s", title && *title ? title : "Untitled");
    snprintf(tab->path, sizeof(tab->path), "%s", path ? path : "");
    if (activate) Edp_DocsActivate(m, id);
    return id;
}

bool Edp_DocsRemove(edpDocMgr_t *m, uint32_t id) {
    int32_t const idx = Edp_DocsFind(m, id);
    if (idx < 0) return false;
    bool const was_active = idx == m->active;
    if (was_active && m->cb.on_deactivate) m->cb.on_deactivate(id, m->tabs[idx].user);
    memmove(&m->tabs[idx], &m->tabs[idx + 1], (m->count - (uint32_t)idx - 1) * sizeof(*m->tabs));
    m->count--;
    if (!m->count) m->active = -1;
    else if (was_active) {
        m->active = MIN(idx, (int32_t)m->count - 1);
        if (m->cb.on_activate) m->cb.on_activate(m->tabs[m->active].id, m->tabs[m->active].user);
    } else if (m->active > idx) m->active--;
    return true;
}

void Edp_DocsUpdate(edpDocMgr_t *m, uint32_t id, cstring_t title, cstring_t path, bool dirty) {
    int32_t const idx = Edp_DocsFind(m, id);
    if (idx < 0) return;
    if (title && *title) snprintf(m->tabs[idx].title, sizeof(m->tabs[idx].title), "%s", title);
    if (path) snprintf(m->tabs[idx].path, sizeof(m->tabs[idx].path), "%s", path);
    m->tabs[idx].dirty = dirty;
}

void Edp_DocsDrawBar(edpDocMgr_t *m, struct nk_context *nk, struct nk_rect bounds, bool modal_lock) {
    if (bounds.w <= 0 || bounds.h <= 0) return;
    edpTheme_t const *t = Edp_Theme();
    nk_flags const fl = NK_WINDOW_NO_SCROLLBAR | (modal_lock ? NK_WINDOW_NO_INPUT : 0);
    nk_style_push_style_item(nk, &nk->style.window.fixed_background, nk_style_item_color(t->chrome));
    nk_style_push_vec2(nk, &nk->style.window.padding, nk_vec2(6.0f, 0.0f));
    nk_style_push_vec2(nk, &nk->style.window.spacing, nk_vec2(0.0f, 0.0f));
    uint32_t switch_to = 0, close_id = 0;
    bool want_new = false;
    if (nk_begin(nk, "edp_doc_tabs", bounds, fl)) {
        struct nk_command_buffer *cv = nk_window_get_canvas(nk);
        struct nk_user_font const *font = nk->style.font;
        nk_layout_row_dynamic(nk, EDP_DOC_TOP, 1), nk_spacing(nk, 1);
        nk_layout_row_begin(nk, NK_STATIC, bounds.h - EDP_DOC_TOP, (int)(m->count * 2 + 2));
        FOR_LOOP(i, m->count) {
            edpDocTab_t const *tab = &m->tabs[i];
            bool const on = (int32_t)i == m->active;
            char label[EDP_DOC_TITLE_MAX + 4];
            snprintf(label, sizeof(label), "%s%s", tab->title, tab->dirty ? " *" : "");
            float const tw = font->width(font->userdata, font->height, label, (int)strlen(label)) + EDP_DOC_TAB_PAD;
            nk_layout_row_push(nk, tw);
            struct nk_rect const tb = nk_widget_bounds(nk);
            /* the title and its close button are one tab: the toolbar's surface under the active one, which joins
             * the toolbar below it, and an accent line along its top, as an editor's document tabs have */
            struct nk_rect const whole = nk_rect(tb.x, tb.y, tw + EDP_DOC_CLOSE_W, bounds.y + bounds.h - tb.y);
            bool const hover = nk_input_is_mouse_hovering_rect(&nk->input, whole);
            if (on || hover) nk_fill_rect(cv, whole, 0.0f, on ? t->surface_alt : t->raised);
            if (on) nk_fill_rect(cv, nk_rect(whole.x, whole.y, whole.w, 2.0f), 0.0f, t->accent);
            nk_style_push_style_item(nk, &nk->style.button.normal, nk_style_item_color(nk_rgba(0, 0, 0, 0)));
            nk_style_push_style_item(nk, &nk->style.button.hover, nk_style_item_color(nk_rgba(0, 0, 0, 0)));
            nk_style_push_style_item(nk, &nk->style.button.active, nk_style_item_color(nk_rgba(0, 0, 0, 0)));
            nk_style_push_color(nk, &nk->style.button.text_normal, on ? t->text : t->text_muted);
            nk_style_push_color(nk, &nk->style.button.text_hover, t->text);
            nk_style_push_float(nk, &nk->style.button.border, 0.0f);
            if (nk_button_label(nk, label) && !on) switch_to = tab->id;
            nk_layout_row_push(nk, EDP_DOC_CLOSE_W);
            nk_style_push_color(nk, &nk->style.button.text_normal, on || hover ? t->text_muted : nk_rgba(0, 0, 0, 0));
            if (nk_button_label(nk, "\xc3\x97")) close_id = tab->id; /* U+00D7, shown on the active or pointed tab */
            nk_style_pop_color(nk), nk_style_pop_float(nk), nk_style_pop_color(nk), nk_style_pop_color(nk);
            nk_style_pop_style_item(nk), nk_style_pop_style_item(nk), nk_style_pop_style_item(nk);
        }
        if (m->cb.on_new_request) {
            nk_layout_row_push(nk, EDP_DOC_PLUS_W);
            nk_style_push_style_item(nk, &nk->style.button.normal, nk_style_item_color(nk_rgba(0, 0, 0, 0)));
            nk_style_push_color(nk, &nk->style.button.text_normal, t->text_muted);
            nk_style_push_float(nk, &nk->style.button.border, 0.0f);
            if (nk_button_label(nk, "+")) want_new = true;
            nk_style_pop_float(nk), nk_style_pop_color(nk), nk_style_pop_style_item(nk);
        }
        nk_layout_row_end(nk);
    }
    nk_end(nk);
    nk_style_pop_vec2(nk), nk_style_pop_vec2(nk), nk_style_pop_style_item(nk);
    if (switch_to) Edp_DocsActivate(m, switch_to);
    if (close_id && m->cb.on_close_request) {
        int32_t const idx = Edp_DocsFind(m, close_id);
        if (idx >= 0) m->cb.on_close_request(close_id, m->tabs[idx].user);
    }
    if (want_new && m->cb.on_new_request) m->cb.on_new_request();
}
