/*
 * ed_chrome.c - the toolbar's centred Test Map and right-hand dock toggles (ed_chrome.h, docs/editor/chrome.md).
 */
#include "ed_chrome.h"
#include <string.h>

#define ED_PLAY_TINT 46    // alpha of 255; the success colour's fill under Test Map, enough to read as the primary action
#define ED_SAVED_R 3.5f    // pixels; the radius of the status bar's saved / unsaved dot
#define ED_SAVED_GAP 10.0f // pixels; from the dot's centre to the map's text on its right
#define ED_LINE_ART 128    // textures; World Editor UI icons marked as line art: the toolbar's, the tools' and the
                           // trigger editor's, about 70 in 1.29.2, with room for more modules

/* The GL names of the textures Ed_ArtIcon marked as line art. */
static struct {
    int gl[ED_LINE_ART];
    uint32_t count;
} edart;

/* An empty slot of the static row that ends where the next widget should start, at window x; none when the row is
 * already past it. A static row places a widget one spacing after the one before. */
static void Ed_ChromeSkipTo(float x) {
    struct nk_context *nk = ed.nk;
    nk_layout_row_push(nk, 1.0f);
    float const at = nk_widget_bounds(nk).x;
    nk_layout_row_push(nk, MAX(0.0f, x - at - nk->style.window.spacing.x));
    nk_spacing(nk, 1);
}

static float Ed_PlayW(cstring_t label) { return Ed_TextWidth(label) + ED_PLAY_PAD; }

bool Ed_ChromePlay(uint32_t gl, cstring_t label, bool can) {
    struct nk_context *nk = ed.nk;
    edpTheme_t const *t = Edp_Theme();
    struct nk_user_font const *f = nk->style.font;
    float const w = Ed_PlayW(label), mid = nk->current->bounds.x + nk->current->bounds.w * 0.5f;
    Ed_ChromeSkipTo(mid - w * 0.5f);
    nk_layout_row_push(nk, w);
    struct nk_rect const r = nk_widget_bounds(nk);
    struct nk_command_buffer *cv = nk_window_get_canvas(nk);
    bool const hot = can && nk_input_is_mouse_hovering_rect(&nk->input, r);
    struct nk_image const img = nk_image_id((int)gl);
    uint8_t const a = can ? 255 : ED_TOOL_FADE;
    float const icon = r.h - 6.0f, ty = r.y + (r.h - f->height) * 0.5f;
    nk_fill_rect(cv, r, EDP_RADIUS_SM, Edp_ColorAlpha(t->success, hot ? 2 * ED_PLAY_TINT : ED_PLAY_TINT));
    nk_stroke_rect(cv, r, EDP_RADIUS_SM, 1.0f, Edp_ColorAlpha(t->success, can ? 200 : 80));
    nk_draw_image(cv, nk_rect(r.x + 7.0f, r.y + 3.0f, icon, icon), &img, nk_rgba(255, 255, 255, a));
    nk_draw_text(cv, nk_rect(r.x + 11.0f + icon, ty, w, f->height), label, (int)strlen(label), f, nk_rgba(0, 0, 0, 0),
                 can ? t->text : t->text_disabled);
    if (!can) return nk_spacing(nk, 1), false;
    nk_style_push_style_item(nk, &nk->style.button.normal, nk_style_item_color(nk_rgba(0, 0, 0, 0)));
    nk_style_push_style_item(nk, &nk->style.button.hover, nk_style_item_color(nk_rgba(0, 0, 0, 0)));
    nk_style_push_style_item(nk, &nk->style.button.active, nk_style_item_color(nk_rgba(0, 0, 0, 0)));
    nk_style_push_float(nk, &nk->style.button.border, 0.0f);
    bool const hit = nk_button_label(nk, "") != 0;
    nk_style_pop_float(nk), nk_style_pop_style_item(nk), nk_style_pop_style_item(nk), nk_style_pop_style_item(nk);
    return hit;
}

void Ed_ChromeMark(struct nk_rect r) {
    struct nk_command_buffer *cv = nk_window_get_canvas(ed.nk);
    nk_fill_rect(cv, r, EDP_RADIUS_SM, ed.picked);
    nk_stroke_rect(cv, r, EDP_RADIUS_SM, 1.0f, Edp_Theme()->accent);
}

void Ed_ChromeSaved(struct nk_rect cell, cstring_t text) {
    if (!ed.doc.open) return;
    edpTheme_t const *t = Edp_Theme();
    float const x = cell.x + cell.w - Ed_TextWidth(text) - ED_SAVED_GAP, y = cell.y + cell.h * 0.5f;
    struct nk_rect const dot = nk_rect(x - ED_SAVED_R, y - ED_SAVED_R, 2 * ED_SAVED_R, 2 * ED_SAVED_R);
    /* a fully rounded rectangle, not nk_fill_circle: the overlay tests count the frame's filled circles as brush marks */
    nk_fill_rect(nk_window_get_canvas(ed.nk), dot, ED_SAVED_R, Ed_Dirty() ? t->warning : t->success);
}

void Ed_ChromeDocks(edpDock_t *dock) {
    static cstring_t const names[3] = { "Outliner", "Inspector", "Console" };
    struct nk_context *nk = ed.nk;
    float w[3], all = 2 * nk->style.window.spacing.x;
    FOR_LOOP(i, 3) w[i] = Ed_TextWidth(names[i]) + ED_DOCK_PAD, all += w[i];
    struct nk_rect const area = nk_window_get_content_region(nk);
    /* toggles that do not fit after Test Map are left out, all three: they once ran past the window's edge
     * ("Insp", #1343); the Command Palette's View commands toggle the same docks */
    nk_layout_row_push(nk, 1.0f);
    if (nk_widget_bounds(nk).x + all > area.x + area.w + 1.0f) return;
    Ed_ChromeSkipTo(area.x + area.w - all);
    nk_layout_row_push(nk, w[0]);
    if (Edp_ButtonPill(nk, names[0], dock->left_open)) Edp_DockToggle(dock, EDP_SLOT_LEFT);
    nk_layout_row_push(nk, w[1]);
    if (Edp_ButtonPill(nk, names[1], dock->right_open && Edp_PanelIsActive(dock, "wc3.inspector")))
        Edp_PanelActivate(dock, "wc3.inspector");
    nk_layout_row_push(nk, w[2]);
    if (Edp_ButtonPill(nk, names[2], dock->bottom_open)) Edp_DockToggle(dock, EDP_SLOT_BOTTOM);
}

void Ed_ArtIconsReset(void) { edart.count = 0; }

uint32_t Ed_ArtIcon(cstring_t path) {
    int const gl = (int)ed.re->GetTextureGLName(ed.re->LoadTexture(path));
    FOR_LOOP(i, edart.count) if (edart.gl[i] == gl) return (uint32_t)gl;
    if (gl && edart.count == ED_LINE_ART)
        fprintf(stderr, "editor: %s is not lifted on a dark theme: %d icons are\n", path, ED_LINE_ART);
    else if (gl)
        edart.gl[edart.count++] = gl;
    return (uint32_t)gl;
}

float Ed_IconLift(int gl) {
    FOR_LOOP(i, edart.count) if (edart.gl[i] == gl) return Edp_Theme()->icon_lift;
    return 0.0f;
}
