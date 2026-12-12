/*
 * edp_theme.c - Obsidian Dark and Studio Light theme palettes and Nuklear style binding (editor/edp_theme.h).
 */
#include "editor/edp_theme.h"
#include <math.h>
#include <string.h>

#define EDP_ACCENT_HOVER_MIX 0.18f // blend ratio toward white for hover highlight on custom accent
#define EDP_ACCENT_SUBTLE_A 54     // alpha of 255; translucent fill behind selected rows and active tool pills
#define EDP_WIN_PAD_X 6.0f         // pixels; default interior horizontal padding for panels
#define EDP_WIN_PAD_Y 4.0f         // pixels; default interior vertical padding for panels
#define EDP_WIN_SPACE_X 5.0f       // pixels; horizontal gap between adjacent controls
#define EDP_WIN_SPACE_Y 4.0f       // pixels; vertical gap between adjacent rows
#define EDP_EDIT_PAD_X 6.0f        // pixels; horizontal text inset inside edit fields
#define EDP_EDIT_PAD_Y 2.0f        // pixels; vertical text inset inside edit fields
#define EDP_ICON_LIFT 0.55f        // 0..1 of lightness; dark theme's lift for line-art icons: black strokes become a
                                   // light grey that reads on its 0.1 surfaces, white fills stay white; 0.45 left
                                   // the faded (disabled) Undo and Redo arrows barely visible
#define EDP_SCROLL_W 10.0f         // pixels; slim modern scrollbar track width

static edpTheme_t const edp_presets[EDP_THEME_COUNT] = {
    [EDP_THEME_DARK] = {
        .id = EDP_THEME_DARK,
        .name = "dark",
        .chrome = { 13, 15, 20, 255 },
        .surface = { 20, 23, 30, 255 },
        .surface_alt = { 26, 30, 40, 255 },
        .well = { 13, 15, 21, 255 },
        .raised = { 36, 42, 54, 255 },
        .raised_hover = { 49, 57, 73, 255 },
        .raised_active = { 29, 34, 45, 255 },
        .border = { 54, 61, 78, 255 },
        .border_subtle = { 36, 41, 53, 255 },
        .text = { 236, 240, 247, 255 },
        .text_muted = { 148, 156, 172, 255 },
        .text_disabled = { 92, 98, 112, 255 },
        .accent = { 45, 130, 246, 255 },
        .accent_hover = { 74, 150, 252, 255 },
        .accent_subtle = { 45, 130, 246, EDP_ACCENT_SUBTLE_A },
        .success = { 72, 199, 142, 255 },
        .warning = { 250, 202, 74, 255 },
        .danger = { 244, 102, 92, 255 },
        .scrim = { 8, 10, 14, 148 },
        .icon_lift = EDP_ICON_LIFT,
    },
    [EDP_THEME_LIGHT] = {
        .id = EDP_THEME_LIGHT,
        .name = "light",
        .chrome = { 236, 239, 245, 255 },
        .surface = { 247, 248, 251, 255 },
        .surface_alt = { 230, 234, 242, 255 },
        .well = { 255, 255, 255, 255 },
        .raised = { 225, 230, 240, 255 },
        .raised_hover = { 210, 218, 232, 255 },
        .raised_active = { 196, 206, 224, 255 },
        .border = { 194, 202, 216, 255 },
        .border_subtle = { 218, 223, 233, 255 },
        .text = { 24, 28, 36, 255 },
        .text_muted = { 92, 101, 118, 255 },
        .text_disabled = { 150, 158, 172, 255 },
        .accent = { 30, 112, 226, 255 },
        .accent_hover = { 54, 132, 238, 255 },
        .accent_subtle = { 30, 112, 226, 44 },
        .success = { 34, 154, 102, 255 },
        .warning = { 196, 134, 18, 255 },
        .danger = { 210, 62, 54, 255 },
        .scrim = { 15, 19, 28, 96 },
    },
};

static edpTheme_t edp_cur;
static bool edp_theme_init;
static bool edp_custom_accent;
static struct nk_color edp_accent_override;

static void Edp_ThemeEnsure(void) {
    if (edp_theme_init) return;
    edp_cur = edp_presets[EDP_THEME_DARK], edp_theme_init = true;
}

struct nk_color Edp_ColorMix(struct nk_color a, struct nk_color b, float t) {
    t = MAX(0.0f, MIN(1.0f, t));
    return nk_rgba((int)roundf(a.r + (b.r - a.r) * t), (int)roundf(a.g + (b.g - a.g) * t),
                   (int)roundf(a.b + (b.b - a.b) * t), (int)roundf(a.a + (b.a - a.a) * t));
}

struct nk_color Edp_ColorAlpha(struct nk_color c, uint8_t a) { return nk_rgba(c.r, c.g, c.b, a); }

edpTheme_t const *Edp_Theme(void) {
    Edp_ThemeEnsure();
    return &edp_cur;
}

edpThemeId_t Edp_ThemeId(void) { return Edp_Theme()->id; }

static void Edp_ApplyAccentOverride(void) {
    if (!edp_custom_accent) return;
    edp_cur.accent = edp_accent_override;
    edp_cur.accent_hover = Edp_ColorMix(edp_accent_override, nk_rgb(255, 255, 255), EDP_ACCENT_HOVER_MIX);
    edp_cur.accent_subtle = Edp_ColorAlpha(edp_accent_override, EDP_ACCENT_SUBTLE_A);
}

void Edp_ThemeSet(edpThemeId_t id) {
    if ((unsigned)id >= EDP_THEME_COUNT) id = EDP_THEME_DARK;
    edp_cur = edp_presets[id], edp_theme_init = true;
    Edp_ApplyAccentOverride();
}

void Edp_ThemeSetByName(cstring_t name) {
    if (name && !strcasecmp(name, "light")) Edp_ThemeSet(EDP_THEME_LIGHT);
    else Edp_ThemeSet(EDP_THEME_DARK);
}

void Edp_ThemeToggle(void) { Edp_ThemeSet(Edp_ThemeId() == EDP_THEME_DARK ? EDP_THEME_LIGHT : EDP_THEME_DARK); }

void Edp_ThemeSetAccent(struct nk_color accent) {
    Edp_ThemeEnsure();
    edp_custom_accent = accent.a > 0, edp_accent_override = accent;
    if (edp_custom_accent) Edp_ApplyAccentOverride();
    else edp_cur = edp_presets[edp_cur.id];
}

/* Maps the active semantic token set onto Nuklear's style tables and modern spacing/rounding metrics. */
void Edp_ThemeApply(struct nk_context *nk) {
    edpTheme_t const *t = Edp_Theme();
    struct nk_color const table[NK_COLOR_COUNT] = {
        [NK_COLOR_TEXT] = t->text,
        [NK_COLOR_WINDOW] = t->surface,
        [NK_COLOR_HEADER] = t->surface_alt,
        [NK_COLOR_BORDER] = t->border_subtle, /* docked panels meet on hairlines, as Unity's and Unreal's do */
        [NK_COLOR_BUTTON] = t->raised,
        [NK_COLOR_BUTTON_HOVER] = t->raised_hover,
        [NK_COLOR_BUTTON_ACTIVE] = t->raised_active,
        [NK_COLOR_TOGGLE] = t->well,
        [NK_COLOR_TOGGLE_HOVER] = t->raised_hover,
        [NK_COLOR_TOGGLE_CURSOR] = t->accent,
        [NK_COLOR_SELECT] = t->surface,
        [NK_COLOR_SELECT_ACTIVE] = t->accent,
        [NK_COLOR_SLIDER] = t->well,
        [NK_COLOR_SLIDER_CURSOR] = t->accent,
        [NK_COLOR_SLIDER_CURSOR_HOVER] = t->accent_hover,
        [NK_COLOR_SLIDER_CURSOR_ACTIVE] = t->accent,
        [NK_COLOR_PROPERTY] = t->well,
        [NK_COLOR_EDIT] = t->well,
        [NK_COLOR_EDIT_CURSOR] = t->accent,
        [NK_COLOR_COMBO] = t->well,
        [NK_COLOR_CHART] = t->well,
        [NK_COLOR_CHART_COLOR] = t->accent,
        [NK_COLOR_CHART_COLOR_HIGHLIGHT] = t->warning,
        [NK_COLOR_SCROLLBAR] = t->surface,
        [NK_COLOR_SCROLLBAR_CURSOR] = t->raised,
        [NK_COLOR_SCROLLBAR_CURSOR_HOVER] = t->raised_hover,
        [NK_COLOR_SCROLLBAR_CURSOR_ACTIVE] = t->accent,
        [NK_COLOR_TAB_HEADER] = t->surface_alt,
        [NK_COLOR_KNOB] = t->well,
        [NK_COLOR_KNOB_CURSOR] = t->accent,
        [NK_COLOR_KNOB_CURSOR_HOVER] = t->accent_hover,
        [NK_COLOR_KNOB_CURSOR_ACTIVE] = t->accent,
    };
    nk_style_from_table(nk, table);
    struct nk_style *s = &nk->style;
    s->window.padding = nk_vec2(EDP_WIN_PAD_X, EDP_WIN_PAD_Y);
    s->window.spacing = nk_vec2(EDP_WIN_SPACE_X, EDP_WIN_SPACE_Y);
    s->window.border = 1.0f;
    s->window.popup_border = 1.0f;
    s->window.menu_border = 1.0f;
    s->window.combo_border = 1.0f;
    s->window.group_border = 1.0f;
    s->window.rounding = 0.0f; /* docked panels are square and flush; floating cards push EDP_RADIUS_MD */
    s->window.scrollbar_size = nk_vec2(EDP_SCROLL_W, EDP_SCROLL_W);
    s->window.header.padding = nk_vec2(8.0f, 5.0f);
    s->window.header.label_padding = nk_vec2(4.0f, 2.0f);
    s->window.header.normal = nk_style_item_color(t->surface_alt);
    s->window.header.hover = nk_style_item_color(t->surface_alt);
    s->window.header.active = nk_style_item_color(t->surface_alt);
    s->window.header.label_normal = t->text;
    s->window.header.label_hover = t->text;
    s->window.header.label_active = t->text;
    s->button.rounding = 2.0f;
    s->button.border = 1.0f;
    s->button.border_color = t->border;
    s->button.padding = nk_vec2(4.0f, 0.5f);
    s->contextual_button.rounding = 1.0f;
    s->contextual_button.padding = nk_vec2(2.0f, 1.0f);
    s->contextual_button.normal = nk_style_item_color(t->surface);
    s->contextual_button.hover = nk_style_item_color(t->raised_hover);
    s->contextual_button.active = nk_style_item_color(t->accent);
    s->menu_button.rounding = 2.0f;
    s->menu_button.padding = nk_vec2(4.0f, 1.0f);
    s->menu_button.normal = nk_style_item_color(t->chrome);
    s->menu_button.hover = nk_style_item_color(t->raised_hover);
    s->menu_button.active = nk_style_item_color(t->raised_active);
    s->selectable.rounding = 2.0f;
    s->selectable.padding = nk_vec2(4.0f, 1.0f);
    s->selectable.normal = nk_style_item_color(nk_rgba(0, 0, 0, 0));
    s->selectable.hover = nk_style_item_color(t->raised);
    s->selectable.pressed = nk_style_item_color(t->raised_active);
    s->selectable.normal_active = nk_style_item_color(t->accent_subtle);
    s->selectable.hover_active = nk_style_item_color(t->accent_subtle);
    s->selectable.pressed_active = nk_style_item_color(t->accent);
    s->selectable.text_normal_active = t->text;
    s->selectable.text_hover_active = t->text;
    s->selectable.text_pressed_active = nk_rgb(255, 255, 255);
    s->edit.rounding = EDP_RADIUS_SM;
    s->edit.border = 1.0f;
    s->edit.border_color = t->border;
    s->edit.padding = nk_vec2(EDP_EDIT_PAD_X, EDP_EDIT_PAD_Y);
    s->combo.rounding = 2.0f;
    s->combo.border = 1.0f;
    s->combo.border_color = t->border;
    s->combo.content_padding = nk_vec2(2.0f, 1.0f);
    s->combo.button_padding = nk_vec2(0.0f, 2.0f);
    s->combo.spacing = nk_vec2(0.0f, 0.0f);
    s->checkbox.border = 1.0f;
    s->checkbox.border_color = t->border;
    s->option.border = 1.0f;
    s->option.border_color = t->border;
    /* a number field's step arrows are quiet glyphs on the field, as Unreal's spin boxes, not white blocks */
    struct nk_style_button *const steps[2] = { &s->property.inc_button, &s->property.dec_button };
    FOR_LOOP(i, 2) {
        steps[i]->normal = steps[i]->active = nk_style_item_color(nk_rgba(0, 0, 0, 0));
        steps[i]->hover = nk_style_item_color(t->raised_hover);
        steps[i]->text_normal = steps[i]->text_background = t->text_disabled;
        steps[i]->text_hover = steps[i]->text_active = t->text;
        steps[i]->border = 0.0f;
    }
    s->property.rounding = EDP_RADIUS_SM;
    s->property.border = 1.0f;
    s->property.border_color = t->border_subtle;
    s->scrollv.rounding = EDP_RADIUS_SM;
    s->scrollv.rounding_cursor = EDP_RADIUS_SM;
    s->scrollh.rounding = EDP_RADIUS_SM;
    s->scrollh.rounding_cursor = EDP_RADIUS_SM;
    s->text.disabled_factor = s->button.disabled_factor = 1.0f;
    s->contextual_button.disabled_factor = s->menu_button.disabled_factor = 1.0f;
    s->checkbox.disabled_factor = s->option.disabled_factor = s->combo.disabled_factor = 1.0f;
}
