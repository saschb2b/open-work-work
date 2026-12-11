/*
 * menu/screens/options_graphics.c — the Video page's rows below Display and the Graphics page
 * (docs/video-and-graphics-options.md#options-rows).
 *
 * Retail Video's seven popup rows (Model Detail to Occlusion) set nothing a modern renderer has, so their frames
 * carry settings that do: Video holds the display settings (frame rate, VSync, render scale, upscaling), Graphics
 * the image settings (particles, shadows, anti-aliasing, texture filtering, sharpening). OptionsMenu.fdf has no
 * Graphics page, so its parts are copies of retail frames: the tab is SoundBackdrop placed where Sound was, with
 * Sound moved one step down, and the page is VideoPanel with its rows moved up into the Display row's slot. Every
 * position and spacing still comes from the FDF.
 */
#include "../menu_screen.h"
#include "options_local.h"

#define OPTIONS_COPY "Graphics" // frame-name prefix; the Graphics page's copies of retail frames are Graphics<name>

/* VideoPanel's popup rows from the top; row N of a page goes into slot N. */
cstring_t const opt_slots[OPT_SLOTS] = {
    "ModelDetail", "AnimQuality", "TextureQuality", "Particles", "Lights", "Shadows", "Occlusion",
};

_Static_assert(VIDEO_ROW_COUNT <= OPT_SLOTS, "the Video page has seven popup rows");
_Static_assert(GRAPHICS_ROW_COUNT <= OPT_SLOTS, "the Graphics page has seven rows");

/* <prefix><name> in place: a copy's name for a retail frame name. */
static void OptionsGfx_Prefix(char *name, size_t size, cstring_t prefix) {
    size_t const len = strlen(name), plen = strlen(prefix);
    if (len + plen >= size) {
        mi.Printf("Options: %s is too long for the %s page's copy\n", name, prefix);
        return;
    }
    memmove(name + plen, name, len + 1);
    memcpy(name, prefix, plen);
}

/* A row's frame, <prefix><slot><part>: the retail frame for Video ("" prefix), its copy for Graphics and Sound. */
frameDef_t *OptionsGfx_Find(frameDef_t *root, cstring_t prefix, cstring_t slot, cstring_t part) {
    char name[sizeof(((frameDef_t *)0)->Name)];
    snprintf(name, sizeof(name), "%s%s%s", prefix, slot, part);
    return root ? UI_FindChildFrame(root, name) : NULL;
}

/* Rows into a page's slots from the top; slots past the last row are hidden. */
static void OptionsGfx_FillRows(frameDef_t *root, cstring_t prefix, optionsRow_t const *rows, uint32_t count) {
    FOR_LOOP(i, OPT_SLOTS) {
        frameDef_t *label = OptionsGfx_Find(root, prefix, opt_slots[i], "Label");
        frameDef_t *back = OptionsGfx_Find(root, prefix, opt_slots[i], "Backdrop");
        frameDef_t *popup = OptionsGfx_Find(back, prefix, opt_slots[i], "Menu");
        frameDef_t *menu = OptionsGfx_Find(popup, prefix, opt_slots[i], "PopupMenuMenu");
        if (!label || !back || !popup || !menu) {
            mi.Printf("Options: %s%s's row is incomplete\n", prefix, opt_slots[i]);
            continue;
        }
        UI_SetHidden(label, i >= count), UI_SetHidden(back, i >= count);
        if (i >= count) continue;
        UI_SetText(label, "%s", rows[i].label);
        OptionsMenu_SetPopupItems(popup, menu, rows[i].items, rows[i].count, OptionsMenu_ItemOf(rows[i].cvar, rows[i].items, rows[i].count, rows[i].fallback));
        OptionsMenu_SetPopupCvar(menu, rows[i].cvar);
    }
}

/* Every named retail frame of the copy becomes <prefix><name>: UI_FindFrame and UI_FindChildFrame answer with the
 * first frame of a name, and the map browser and the generated bindings look the Video page's frames up by name.
 * A popup names its menu, so that reference follows. Children named after templates keep their names. */
static void OptionsGfx_Rename(frameDef_t *panel, cstring_t prefix) {
    static cstring_t const named[] = {
        "VideoOptionsTitle", "GammaLabel", "GammaDarkLabel", "GammaSlider", "GammaNotch", "GammaNotchLabel",
        "GammaBrightLabel", "Resolution",
    };
    static cstring_t const parts[] = { "", "Label", "Backdrop", "Menu", "PopupMenuMenu" };
    uint32_t const nnamed = sizeof(named) / sizeof(*named);
    FOR_LOOP(i, nnamed + OPT_SLOTS) {
        FOR_LOOP(j, sizeof(parts) / sizeof(*parts)) {
            frameDef_t *frame = OptionsGfx_Find(panel, "", i < nnamed ? named[i] : opt_slots[i - nnamed], parts[j]);
            if (!frame) continue;
            OptionsGfx_Prefix(frame->Name, sizeof(frame->Name), prefix);
            if (frame->Type == FT_POPUPMENU)
                OptionsGfx_Prefix(frame->Popup.MenuFrame, sizeof(frame->Popup.MenuFrame), prefix);
        }
    }
}

/* Row 0 takes Display's slot, row N the place AnimQuality has below ModelDetail; both models are read before their
 * own frames move, and moving AnimQuality onto its own place changes nothing. Row 0's popup stays on the hidden
 * Display label, as Display's own does, so the column lines up with the Video page's whatever the labels say. */
static void OptionsGfx_PlaceRows(frameDef_t *panel) {
    frameDef_t *label[OPT_SLOTS], *back[OPT_SLOTS];
    frameDef_t const *res_label = OptionsGfx_Find(panel, OPTIONS_COPY, "Resolution", "Label");
    frameDef_t const *res_back = OptionsGfx_Find(panel, OPTIONS_COPY, "Resolution", "Backdrop");
    frameDef_t const *step_label = OptionsGfx_Find(panel, OPTIONS_COPY, "AnimQuality", "Label");
    frameDef_t const *step_back = OptionsGfx_Find(panel, OPTIONS_COPY, "AnimQuality", "Backdrop");
    frameDef_t const *top_label = OptionsGfx_Find(panel, OPTIONS_COPY, "ModelDetail", "Label");
    frameDef_t const *top_back = OptionsGfx_Find(panel, OPTIONS_COPY, "ModelDetail", "Backdrop");

    FOR_LOOP(i, OPT_SLOTS) {
        label[i] = OptionsGfx_Find(panel, OPTIONS_COPY, opt_slots[i], "Label");
        back[i] = OptionsGfx_Find(panel, OPTIONS_COPY, opt_slots[i], "Backdrop");
        UI_TakePlace(label[i], i ? step_label : res_label, i ? top_label : NULL, i ? label[i - 1] : NULL);
        UI_TakePlace(back[i], i ? step_back : res_back, i ? top_back : NULL, i ? back[i - 1] : NULL);
    }
}

/* The Graphics tab sits where Sound was, below Video, and Sound one step further down; keyboard focus follows. */
static frameDef_t *OptionsGfx_BuildTab(OptionsMenu_t const *m) {
    frameDef_t *tab = UI_CloneFrameTree(m->SoundBackdrop, (frameDef_t *)m->SoundBackdrop->Parent), *button, *text;
    if (!tab) return NULL;
    snprintf(tab->Name, sizeof(tab->Name), "GraphicsBackdrop");
    UI_TakePlace(tab, m->SoundBackdrop, NULL, NULL);
    UI_TakePlace(m->SoundBackdrop, m->SoundBackdrop, m->VideoBackdrop, tab);
    if ((button = UI_FindChildFrame(tab, "SoundButton"))) {
        snprintf(button->Name, sizeof(button->Name), "GraphicsButton");
        snprintf(button->Control.ShortcutKey, sizeof(button->Control.ShortcutKey), "R");
        snprintf(button->Control.TabFocusNext, sizeof(button->Control.TabFocusNext), "SoundButton");
        UI_SetOnClick(button, "menu_options_graphics");
        if (button->TextStorage[0] && (text = UI_FindChildFrame(button, button->TextStorage)))
            UI_SetText(text, "Graphics");
    }
    if (m->VideoButton)
        snprintf(m->VideoButton->Control.TabFocusNext, sizeof(m->VideoButton->Control.TabFocusNext), "GraphicsButton");
    return tab;
}

/* A copy of VideoPanel under parent, named <prefix>Panel, its retail frames renamed <prefix><name> and its Gamma and
 * Display rows hidden: the rows a page built from the Video page's popups starts with. */
frameDef_t *OptionsGfx_CopyVideoPanel(OptionsMenu_t const *m, cstring_t prefix, frameDef_t *parent) {
    static cstring_t const unused[] = {
        "GammaLabel", "GammaDarkLabel", "GammaSlider", "GammaNotch", "GammaBrightLabel", "ResolutionLabel",
        "ResolutionBackdrop",
    };
    frameDef_t *panel = m->VideoPanel ? UI_CloneFrameTree(m->VideoPanel, parent) : NULL;
    if (!panel) {
        mi.Printf("Options: no VideoPanel to make the %s page from\n", prefix);
        return NULL;
    }
    snprintf(panel->Name, sizeof(panel->Name), "%sPanel", prefix);
    OptionsGfx_Rename(panel, prefix);
    FOR_LOOP(i, sizeof(unused) / sizeof(*unused)) {
        frameDef_t *frame = OptionsGfx_Find(panel, prefix, unused[i], "");
        if (frame) UI_SetHidden(frame, true);
    }
    return panel;
}

/* The Graphics tab and page, made once per load of the options FDF: a copy found by name means this load has them. */
static frameDef_t *OptionsGfx_Build(OptionsMenu_t const *m) {
    frameDef_t *panel = UI_FindFrame("GraphicsPanel"), *title;

    if (panel) return panel;
    if (!m->VideoPanel || !m->SoundBackdrop || !m->VideoBackdrop ||
        !(panel = OptionsGfx_CopyVideoPanel(m, OPTIONS_COPY, (frameDef_t *)m->VideoPanel->Parent)) ||
        !OptionsGfx_BuildTab(m)) {
        mi.Printf("Options: no VideoPanel and SoundBackdrop to make the Graphics page from\n");
        return NULL;
    }
    OptionsGfx_PlaceRows(panel);
    if ((title = OptionsGfx_Find(panel, OPTIONS_COPY, "VideoOptionsTitle", ""))) UI_SetText(title, "Graphics Options");
    return panel;
}

static float OptionsGfx_GammaNotch(OptionsMenu_t const *m) { return OptionsGammaNotch(m->GammaNotch, m->GammaSlider); }

/* Slider position (0..1) and r_gamma, both ways: the notch is 1.0, the ends OPTIONS_GAMMA_DARK and _BRIGHT. */
static float OptionsGfx_GammaOf(float pos, float notch) {
    return pos <= notch ? OPTIONS_GAMMA_DARK + (1.0f - OPTIONS_GAMMA_DARK) * pos / notch
                        : 1.0f + (OPTIONS_GAMMA_BRIGHT - 1.0f) * (pos - notch) / (1.0f - notch);
}
static float OptionsGfx_PosOf(float gamma, float notch) {
    gamma = MAX(OPTIONS_GAMMA_DARK, MIN(OPTIONS_GAMMA_BRIGHT, gamma));
    return gamma <= 1.0f ? notch * (gamma - OPTIONS_GAMMA_DARK) / (1.0f - OPTIONS_GAMMA_DARK)
                         : notch + (1.0f - notch) * (gamma - 1.0f) / (OPTIONS_GAMMA_BRIGHT - 1.0f);
}

static float gamma_shown = -1.0f; /* slider value last written to r_gamma or read from it; a move changes it */

static void OptionsGfx_InitGamma(OptionsMenu_t const *m) {
    frameDef_t *s = m->GammaSlider;
    cstring_t value = mi.Cvar_String("r_gamma", "1");
    if (!s || s->Slider.MaxValue <= s->Slider.MinValue) return;
    s->Slider.InitialValue = s->Slider.MinValue + OptionsGfx_PosOf(value ? (float)atof(value) : 1.0f, OptionsGfx_GammaNotch(m)) *
                             (s->Slider.MaxValue - s->Slider.MinValue);
    gamma_shown = s->Slider.InitialValue;
}

/* Every frame the options screen is up: a moved slider sets r_gamma, which the renderer applies at once. */
void OptionsMenu_RefreshGamma(OptionsMenu_t const *m) {
    frameDef_t const *s = m->GammaSlider;
    char text[16];
    if (!s || gamma_shown < 0 || s->Slider.InitialValue == gamma_shown || s->Slider.MaxValue <= s->Slider.MinValue) return;
    gamma_shown = s->Slider.InitialValue;
    snprintf(text, sizeof(text), "%.2f", OptionsGfx_GammaOf((gamma_shown - s->Slider.MinValue) / (s->Slider.MaxValue - s->Slider.MinValue), OptionsGfx_GammaNotch(m)));
    mi.Cvar_Set("r_gamma", text);
}

/* Video's gamma and rows below Display, the Graphics page (built if this load has none), and each setting's value. */
void OptionsMenu_InitRows(OptionsMenu_t const *m) {
    frameDef_t *panel;
    OptionsGfx_InitGamma(m);
    OptionsGfx_FillRows(m->VideoPanel, "", video_rows, VIDEO_ROW_COUNT);
    if ((panel = OptionsGfx_Build(m)))
        OptionsGfx_FillRows(panel, OPTIONS_COPY, graphics_rows, GRAPHICS_ROW_COUNT);
}
