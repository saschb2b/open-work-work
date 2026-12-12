/*
 * edp_dock.c - dockable workspace geometry, resizable splitters, tabbed panel hosts and workspace presets
 * (editor/edp_dock.h).
 */
#include "editor/edp_dock.h"
#include "editor/edp_theme.h"
#include <stdio.h>
#include <string.h>

#define EDP_SPLIT_LEFT 1    // drag_split state: dragging left dock right edge
#define EDP_SPLIT_RIGHT 2   // drag_split state: dragging right dock left edge
#define EDP_SPLIT_BOTTOM 3  // drag_split state: dragging bottom drawer top edge
#define EDP_TAB_INSET 4.0f  // pixels; chrome left of a dock slot's first tab
#define EDP_TAB_TOP 3.0f    // pixels; chrome above the tabs, so the active one reads as lifted onto its panel
#define EDP_TAB_PAD 22.0f   // pixels; a tab's width beyond its title's, 11 on each side as Unity's tabs have
#define EDP_SPLIT_LINE 1.0f // pixels; the hairline a splitter shows at rest; its 5-pixel grab area stays the chrome
#define EDP_SPLIT_HOT 2.0f  // pixels; the accent line while the pointer is on a splitter or drags it

static cstring_t const edp_ws_names[EDP_WS_COUNT] = {
    [EDP_WS_TERRAIN] = "Terrain",
    [EDP_WS_OBJECTS] = "Objects",
    [EDP_WS_TRIGGERS] = "Triggers",
    [EDP_WS_ASSETS] = "Assets",
};

cstring_t Edp_WorkspaceName(edpWorkspace_t ws) {
    return (unsigned)ws < EDP_WS_COUNT ? edp_ws_names[ws] : edp_ws_names[EDP_WS_TERRAIN];
}

void Edp_DockInit(edpDock_t *d) {
    memset(d, 0, sizeof(*d));
    d->preset = EDP_WS_TERRAIN;
    d->left_w = EDP_LEFT_DEFAULT, d->right_w = EDP_RIGHT_DEFAULT, d->bottom_h = EDP_BOTTOM_DEFAULT;
    d->left_open = true, d->right_open = true, d->bottom_open = false, d->show_doc_tabs = true;
}

void Edp_DockShutdown(edpDock_t *d) { memset(d, 0, sizeof(*d)); }

edpPanel_t *Edp_PanelFind(edpDock_t *d, cstring_t id) {
    if (!id || !*id) return NULL;
    FOR_LOOP(i, d->num_panels) if (!strcmp(d->panels[i].id, id)) return &d->panels[i];
    return NULL;
}

bool Edp_PanelRegister(edpDock_t *d, edpPanel_t const *panel) {
    if (!panel || !panel->id[0] || !panel->draw) return false;
    edpPanel_t *slot = Edp_PanelFind(d, panel->id);
    if (!slot) {
        if (d->num_panels >= EDP_MAX_PANELS) {
            fprintf(stderr, "editor: panel registry full (%d); dropping %s\n", EDP_MAX_PANELS, panel->id);
            return false;
        }
        slot = &d->panels[d->num_panels++];
    }
    *slot = *panel;
    if (slot->open && !d->active[slot->slot][0]) memcpy(d->active[slot->slot], slot->id, sizeof(d->active[slot->slot]));
    return true;
}

void Edp_PanelActivate(edpDock_t *d, cstring_t id) {
    edpPanel_t *p = Edp_PanelFind(d, id);
    if (!p) return;
    p->open = true;
    memcpy(d->active[p->slot], p->id, sizeof(d->active[p->slot]));
    if (p->slot == EDP_SLOT_LEFT) d->left_open = true;
    else if (p->slot == EDP_SLOT_RIGHT) d->right_open = true;
    else if (p->slot == EDP_SLOT_BOTTOM) d->bottom_open = true;
}

static bool Edp_PanelShown(edpPanel_t const *p) { return p->open && (!p->visible || p->visible(p->user)); }

void Edp_PanelClose(edpDock_t *d, cstring_t id) {
    edpPanel_t *p = Edp_PanelFind(d, id);
    if (!p || !p->closable) return;
    p->open = false;
    if (strcmp(d->active[p->slot], p->id)) return;
    d->active[p->slot][0] = '\0';
    FOR_LOOP(i, d->num_panels) {
        if (d->panels[i].slot == p->slot && Edp_PanelShown(&d->panels[i])) {
            memcpy(d->active[p->slot], d->panels[i].id, sizeof(d->active[p->slot]));
            return;
        }
    }
}

bool Edp_PanelIsActive(edpDock_t const *d, cstring_t id) {
    if (!id || !*id) return false;
    FOR_LOOP(s, EDP_SLOT_COUNT) if (!strcmp(d->active[s], id)) return true;
    return false;
}

void Edp_DockSetOpen(edpDock_t *d, edpSlot_t slot, bool open) {
    if (slot == EDP_SLOT_LEFT) d->left_open = open;
    else if (slot == EDP_SLOT_RIGHT) d->right_open = open;
    else if (slot == EDP_SLOT_BOTTOM) d->bottom_open = open;
}

void Edp_DockToggle(edpDock_t *d, edpSlot_t slot) {
    if (slot == EDP_SLOT_LEFT) d->left_open = !d->left_open;
    else if (slot == EDP_SLOT_RIGHT) d->right_open = !d->right_open;
    else if (slot == EDP_SLOT_BOTTOM) d->bottom_open = !d->bottom_open;
}

void Edp_DockApplyPreset(edpDock_t *d, edpWorkspace_t ws) {
    if ((unsigned)ws >= EDP_WS_COUNT) ws = EDP_WS_TERRAIN;
    d->preset = ws;
    if (ws == EDP_WS_TERRAIN) d->left_open = true, d->right_open = true, d->bottom_open = false;
    else if (ws == EDP_WS_OBJECTS) d->left_open = false, d->right_open = true, d->bottom_open = false;
    else if (ws == EDP_WS_TRIGGERS) d->left_open = false, d->right_open = false, d->bottom_open = true;
    else if (ws == EDP_WS_ASSETS) d->left_open = true, d->right_open = false, d->bottom_open = false;
}

static bool Edp_SlotHasVisible(edpDock_t const *d, edpSlot_t slot) {
    FOR_LOOP(i, d->num_panels) if (d->panels[i].slot == slot && Edp_PanelShown(&d->panels[i])) return true;
    return false;
}

/* Computes non-overlapping pixel rectangles for all chrome bars, dock panels, splitters and the center area. */
void Edp_DockCompute(edpDock_t *d, float win_w, float win_h) {
    edpLayoutRects_t *r = &d->rects;
    memset(r, 0, sizeof(*r));
    float y = 0.0f;
    r->menu = nk_rect(0, y, win_w, EDP_BAR_H), y += EDP_BAR_H;
    if (d->show_doc_tabs) r->doc_tabs = nk_rect(0, y, win_w, EDP_TABBAR_H), y += EDP_TABBAR_H;
    r->toolbar = nk_rect(0, y, win_w, EDP_TOOLBAR_H), y += EDP_TOOLBAR_H;
    r->status = nk_rect(0, MAX(y, win_h - EDP_STATUS_H), win_w, EDP_STATUS_H);
    float const body_h = MAX(0.0f, r->status.y - y);
    bool const has_l = d->left_open && Edp_SlotHasVisible(d, EDP_SLOT_LEFT);
    bool const has_r = d->right_open && Edp_SlotHasVisible(d, EDP_SLOT_RIGHT);
    bool const has_b = d->bottom_open && Edp_SlotHasVisible(d, EDP_SLOT_BOTTOM);
    float lw = has_l ? MAX(EDP_DOCK_MIN_W, MIN(d->left_w, EDP_DOCK_MAX_W)) : 0.0f;
    float rw = has_r ? MAX(EDP_DOCK_MIN_W, MIN(d->right_w, EDP_DOCK_MAX_W)) : 0.0f;
    float const max_sides = MAX(0.0f, win_w - EDP_CENTER_MIN_W - (has_l ? EDP_SPLITTER_W : 0) - (has_r ? EDP_SPLITTER_W : 0));
    if (lw + rw > max_sides && lw + rw > 0.0f) {
        float const k = max_sides / (lw + rw);
        lw *= k, rw *= k;
    }
    float const cx = has_l ? lw + EDP_SPLITTER_W : 0.0f;
    float const cw = MAX(0.0f, win_w - cx - (has_r ? rw + EDP_SPLITTER_W : 0.0f));
    float bh = has_b ? MAX(EDP_DOCK_MIN_H, MIN(d->bottom_h, EDP_DOCK_MAX_H)) : 0.0f;
    float const max_b = MAX(0.0f, body_h - EDP_CENTER_MIN_H - (has_b ? EDP_SPLITTER_W : 0.0f));
    if (bh > max_b) bh = max_b;
    float const ch = MAX(0.0f, body_h - (has_b ? bh + EDP_SPLITTER_W : 0.0f));
    if (has_l) {
        r->left = nk_rect(0, y, lw, body_h);
        r->split_left = nk_rect(lw, y, EDP_SPLITTER_W, body_h);
    }
    if (has_r) {
        r->right = nk_rect(win_w - rw, y, rw, body_h);
        r->split_right = nk_rect(win_w - rw - EDP_SPLITTER_W, y, EDP_SPLITTER_W, body_h);
    }
    if (has_b) {
        r->bottom = nk_rect(cx, y + ch + EDP_SPLITTER_W, cw, bh);
        r->split_bottom = nk_rect(cx, y + ch, cw, EDP_SPLITTER_W);
    }
    r->center = nk_rect(cx, y, cw, ch);
}

void Edp_DockHandleSplitters(edpDock_t *d, struct nk_context *nk, float win_w, float win_h) {
    struct nk_input const *in = &nk->input;
    struct nk_mouse_button const *left = &in->mouse.buttons[NK_BUTTON_LEFT];
    if (!left->down) { d->drag_split = 0; return; }
    if (!d->drag_split && left->clicked) {
        if (d->rects.split_left.w > 0 && nk_input_is_mouse_hovering_rect(in, d->rects.split_left)) d->drag_split = EDP_SPLIT_LEFT;
        else if (d->rects.split_right.w > 0 && nk_input_is_mouse_hovering_rect(in, d->rects.split_right)) d->drag_split = EDP_SPLIT_RIGHT;
        else if (d->rects.split_bottom.h > 0 && nk_input_is_mouse_hovering_rect(in, d->rects.split_bottom)) d->drag_split = EDP_SPLIT_BOTTOM;
    }
    if (d->drag_split == EDP_SPLIT_LEFT)
        d->left_w = MAX(EDP_DOCK_MIN_W, MIN(in->mouse.pos.x, EDP_DOCK_MAX_W));
    else if (d->drag_split == EDP_SPLIT_RIGHT)
        d->right_w = MAX(EDP_DOCK_MIN_W, MIN(win_w - in->mouse.pos.x, EDP_DOCK_MAX_W));
    else if (d->drag_split == EDP_SPLIT_BOTTOM)
        d->bottom_h = MAX(EDP_DOCK_MIN_H, MIN(win_h - EDP_STATUS_H - in->mouse.pos.y, EDP_DOCK_MAX_H));
    if (d->drag_split) Edp_DockCompute(d, win_w, win_h);
}

static uint32_t Edp_CollectSlot(edpDock_t *d, edpSlot_t slot, edpPanel_t **out, uint32_t max) {
    uint32_t n = 0;
    FOR_LOOP(i, d->num_panels)
        if (d->panels[i].slot == slot && Edp_PanelShown(&d->panels[i]) && n < max) out[n++] = &d->panels[i];
    for (uint32_t i = 1; i < n; i++) {
        edpPanel_t *cur = out[i];
        uint32_t j = i;
        while (j > 0 && out[j - 1]->order > cur->order) out[j] = out[j - 1], j--;
        out[j] = cur;
    }
    return n;
}

static struct nk_rect Edp_SlotRect(edpDock_t const *d, edpSlot_t slot) {
    if (slot == EDP_SLOT_LEFT) return d->rects.left;
    if (slot == EDP_SLOT_RIGHT) return d->rects.right;
    if (slot == EDP_SLOT_BOTTOM) return d->rects.bottom;
    return d->rects.center;
}

/* Draws the tab strip header and active panel content inside one dock slot. */
void Edp_DockDrawSlot(edpDock_t *d, struct nk_context *nk, edpSlot_t slot, bool modal_lock) {
    static cstring_t const ids[EDP_SLOT_COUNT] = { "edp_dock_left", "edp_dock_right", "edp_dock_bottom", "edp_dock_center" };
    edpPanel_t *list[EDP_MAX_PANELS];
    uint32_t const n = Edp_CollectSlot(d, slot, list, EDP_MAX_PANELS);
    struct nk_rect const r = Edp_SlotRect(d, slot);
    if (!n || r.w <= 0 || r.h <= 0) return;
    edpPanel_t *active = list[0];
    FOR_LOOP(i, n) if (!strcmp(list[i]->id, d->active[slot])) active = list[i];
    memcpy(d->active[slot], active->id, sizeof(d->active[slot]));
    edpTheme_t const *t = Edp_Theme();
    nk_flags const lock = modal_lock ? NK_WINDOW_NO_INPUT : 0;
    /* Tab strip along the top of the slot, as Unity's and Unreal's panel tabs: the active tab is the panel's own surface
     * and reaches the strip's bottom so it joins the body below, with an accent line on its top edge; the others are
     * muted text on the chrome until the pointer is on them. A hairline under the strip ends at the active tab. */
    struct nk_rect const bar = nk_rect(r.x, r.y, r.w, EDP_TABBAR_H);
    nk_style_push_style_item(nk, &nk->style.window.fixed_background, nk_style_item_color(t->chrome));
    nk_style_push_vec2(nk, &nk->style.window.padding, nk_vec2(EDP_TAB_INSET, 0.0f));
    nk_style_push_vec2(nk, &nk->style.window.spacing, nk_vec2(1.0f, 0.0f));
    char bar_id[64];
    snprintf(bar_id, sizeof(bar_id), "%s_tabs", ids[slot]);
    if (nk_begin(nk, bar_id, bar, NK_WINDOW_NO_SCROLLBAR | lock)) {
        struct nk_command_buffer *cv = nk_window_get_canvas(nk);
        struct nk_user_font const *font = nk->style.font;
        struct nk_rect on_r = { 0 };
        nk_layout_row_dynamic(nk, EDP_TAB_TOP, 1), nk_spacing(nk, 1);
        nk_layout_row_begin(nk, NK_STATIC, EDP_TABBAR_H - EDP_TAB_TOP, (int)(n * 2 + 1));
        FOR_LOOP(i, n) {
            edpPanel_t *p = list[i];
            bool const on = p == active;
            float const tw = font->width(font->userdata, font->height, p->title, (int)strlen(p->title)) + EDP_TAB_PAD;
            nk_layout_row_push(nk, tw);
            struct nk_rect const tb = nk_widget_bounds(nk);
            struct nk_rect const face = nk_rect(tb.x, tb.y, tb.w, bar.y + bar.h - tb.y);
            bool const hover = nk_input_is_mouse_hovering_rect(&nk->input, face);
            /* the face is drawn here, to the strip's bottom, and the button over it is clear */
            if (on || hover) nk_fill_rect(cv, face, 0.0f, on ? t->surface : t->raised);
            if (on) nk_fill_rect(cv, nk_rect(tb.x, tb.y, tb.w, 2.0f), 0.0f, t->accent), on_r = face;
            nk_style_push_style_item(nk, &nk->style.button.normal, nk_style_item_color(nk_rgba(0, 0, 0, 0)));
            nk_style_push_style_item(nk, &nk->style.button.hover, nk_style_item_color(nk_rgba(0, 0, 0, 0)));
            nk_style_push_style_item(nk, &nk->style.button.active, nk_style_item_color(nk_rgba(0, 0, 0, 0)));
            nk_style_push_color(nk, &nk->style.button.text_normal, on ? t->text : t->text_muted);
            nk_style_push_color(nk, &nk->style.button.text_hover, t->text);
            nk_style_push_float(nk, &nk->style.button.border, 0.0f);
            if (nk_button_label(nk, p->title)) memcpy(d->active[slot], p->id, sizeof(d->active[slot]));
            nk_style_pop_float(nk), nk_style_pop_color(nk), nk_style_pop_color(nk);
            nk_style_pop_style_item(nk), nk_style_pop_style_item(nk), nk_style_pop_style_item(nk);
            if (p->closable) {
                nk_layout_row_push(nk, 18.0f);
                nk_style_push_style_item(nk, &nk->style.button.normal, nk_style_item_color(nk_rgba(0, 0, 0, 0)));
                nk_style_push_color(nk, &nk->style.button.text_normal, t->text_muted);
                nk_style_push_float(nk, &nk->style.button.border, 0.0f);
                if (nk_button_label(nk, "\xc3\x97")) Edp_PanelClose(d, p->id); /* U+00D7, the multiplication sign */
                nk_style_pop_float(nk), nk_style_pop_color(nk), nk_style_pop_style_item(nk);
            }
        }
        nk_layout_row_end(nk);
        float const base = bar.y + bar.h - 1.0f, end = on_r.x + on_r.w;
        nk_fill_rect(cv, nk_rect(bar.x, base, MAX(0.0f, on_r.x - bar.x), 1.0f), 0.0f, t->border_subtle);
        nk_fill_rect(cv, nk_rect(end, base, MAX(0.0f, bar.x + bar.w - end), 1.0f), 0.0f, t->border_subtle);
    }
    nk_end(nk);
    nk_style_pop_vec2(nk), nk_style_pop_vec2(nk), nk_style_pop_style_item(nk);
    /* Active panel body below the tab strip. */
    struct nk_rect const body = nk_rect(r.x, r.y + EDP_TABBAR_H, r.w, MAX(0.0f, r.h - EDP_TABBAR_H));
    active->draw(active, nk, body);
}

void Edp_DockDrawSplitters(edpDock_t const *d, struct nk_context *nk) {
    edpTheme_t const *t = Edp_Theme();
    struct nk_rect const splits[3] = { d->rects.split_left, d->rects.split_right, d->rects.split_bottom };
    static cstring_t const names[3] = { "edp_sp_l", "edp_sp_r", "edp_sp_b" };
    FOR_LOOP(i, 3) {
        if (splits[i].w <= 0 || splits[i].h <= 0) continue;
        bool const hot = d->drag_split == (int32_t)(i + 1) || nk_input_is_mouse_hovering_rect(&nk->input, splits[i]);
        struct nk_rect const s = splits[i];
        float const lw = hot ? EDP_SPLIT_HOT : EDP_SPLIT_LINE;
        bool const vert = s.h > s.w;
        /* the gutter is the chrome, with one centred line: a hairline at rest, the accent while it is grabbed */
        nk_style_push_style_item(nk, &nk->style.window.fixed_background, nk_style_item_color(t->chrome));
        nk_style_push_vec2(nk, &nk->style.window.padding, nk_vec2(0.0f, 0.0f));
        if (nk_begin(nk, names[i], s, NK_WINDOW_NO_SCROLLBAR)) {
            struct nk_rect const line = vert ? nk_rect(s.x + (s.w - lw) * 0.5f, s.y, lw, s.h)
                                             : nk_rect(s.x, s.y + (s.h - lw) * 0.5f, s.w, lw);
            nk_fill_rect(nk_window_get_canvas(nk), line, 0.0f, hot ? t->accent : t->border_subtle);
        }
        nk_end(nk);
        nk_style_pop_vec2(nk), nk_style_pop_style_item(nk);
    }
}

bool Edp_DockCenterIsViewport(edpDock_t const *d, cstring_t viewport_id) {
    return !d->active[EDP_SLOT_CENTER][0] || !strcmp(d->active[EDP_SLOT_CENTER], viewport_id);
}
