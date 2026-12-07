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
#define OPTIONS_GAMMA_DARK 0.5f // r_gamma at the slider's Dark end; the renderer's lowest (R_POST_GAMMA_MIN)
#define OPTIONS_GAMMA_BRIGHT 2.2f // r_gamma at the Bright end; lifts night maps' shadows without washing out the sky

/* One row: what it says and the cvar it sets. Each cvar applies at once (the renderer and the main loop read it every
 * frame), as the retail popups' cvars do. */
typedef struct {
    cstring_t label;
    cstring_t cvar;
    optionsMenuItem_t const *items;
    uint32_t count;
    uint32_t fallback;              /* item shown when the cvar holds none of the values */
} optionsRow_t;

/* VideoPanel's popup rows from the top; row N of a page goes into slot N. */
static cstring_t const opt_slots[] = {
    "ModelDetail", "AnimQuality", "TextureQuality", "Particles", "Lights", "Shadows", "Occlusion",
};

static optionsMenuItem_t const opt_fps[] = {
    { "30", 30 },
    { "60", 60 },
    { "64", 64 },
    { "120", 120 },
    { "144", 144 },
    { "165", 165 },
    { "240", 240 },
    { "Unlimited", 0 },
};
static optionsMenuItem_t const opt_toggle[] = {
    { "OFF", 0 },
    { "ON", 1 },
};
static optionsMenuItem_t const opt_scale[] = {
    { "100%", 100 },
    { "90%", 90 },
    { "80%", 80 },
    { "75%", 75 },
    { "67%", 67 },
    { "50%", 50 },
};
static optionsMenuItem_t const opt_upscale[] = {
    { "Bilinear", 0 },
    { "FSR 1", 1 },
};
static optionsMenuItem_t const opt_quality[] = {
    { "LOW", 0 },
    { "MEDIUM", 1 },
    { "HIGH", 2 },
};
static optionsMenuItem_t const opt_shadows[] = { /* r_unit_shadows, as the in-game Options page offers it */
    { "OFF", 0 },
    { "Classic", 1 },
    { "Real-time", 2 },
};
static optionsMenuItem_t const opt_aa[] = {
    { "OFF", 0 },
    { "FXAA", 1 },
};
static optionsMenuItem_t const opt_aniso[] = {
    { "OFF", 1 },
    { "2x", 2 },
    { "4x", 4 },
    { "8x", 8 },
    { "16x", 16 },
};
static optionsMenuItem_t const opt_sharpen[] = {
    { "OFF", 0 },
    { "LOW", 25 },
    { "MEDIUM", 50 },
    { "HIGH", 100 },
};

#define OPT_ROW(LABEL, CVAR, ITEMS, FALLBACK) { LABEL, CVAR, ITEMS, sizeof(ITEMS) / sizeof(*ITEMS), FALLBACK }

static optionsRow_t const video_rows[] = {
    OPT_ROW("Frame Rate Limit:", "com_maxfps", opt_fps, 2),
    OPT_ROW("Vertical Sync:", "r_vsync", opt_toggle, 0),
#ifndef __ANDROID__ /* Android's Display row is its render scale (options_menu.c) */
    OPT_ROW("Render Scale:", "r_render_scale", opt_scale, 0),
#endif
    OPT_ROW("Upscaling:", "r_upscale", opt_upscale, 0),
};
static optionsRow_t const graphics_rows[] = {
    OPT_ROW("Particles:", "r_particles", opt_quality, 2),
    OPT_ROW("Unit Shadows:", "r_unit_shadows", opt_shadows, 1),
    OPT_ROW("Anti-aliasing:", "r_fxaa", opt_aa, 0),
    OPT_ROW("Texture Filtering:", "r_anisotropy", opt_aniso, 0),
    OPT_ROW("Sharpening:", "r_sharpen", opt_sharpen, 0),
};

#define OPT_SLOTS (sizeof(opt_slots) / sizeof(*opt_slots))

_Static_assert(sizeof(video_rows) / sizeof(*video_rows) <= OPT_SLOTS, "the Video page has seven popup rows");
_Static_assert(sizeof(graphics_rows) / sizeof(*graphics_rows) <= OPT_SLOTS, "the Graphics page has seven rows");

/* A row takes the place `slot` has in the FDF: its anchors, with those on `from` moved to `to`. A column then
 * closes up where rows were removed and keeps the FDF's spacing. */
void OptionsMenu_TakePlace(frameDef_t *row, frameDef_t const *slot, frameDef_t const *from, frameDef_t const *to) {
    if (!row || !slot) {
        mi.Printf("Options: no %s to place %s in\n", slot ? "row" : "slot", row ? row->Name : slot->Name);
        return;
    }
    row->Points = slot->Points;
    row->AnyPointsSet = true;
    FOR_LOOP(i, FPP_COUNT) {
        if (row->Points.x[i].relativeTo == from) row->Points.x[i].relativeTo = to;
        if (row->Points.y[i].relativeTo == from) row->Points.y[i].relativeTo = to;
    }
}

/* Graphics<name> in place: the copy's name for a retail frame name. */
static void OptionsGfx_Prefix(char *name, size_t size) {
    size_t const len = strlen(name);
    if (len + sizeof(OPTIONS_COPY) > size) {
        mi.Printf("Options: %s is too long for the Graphics page's copy\n", name);
        return;
    }
    memmove(name + sizeof(OPTIONS_COPY) - 1, name, len + 1);
    memcpy(name, OPTIONS_COPY, sizeof(OPTIONS_COPY) - 1);
}

/* A row's frame, <prefix><slot><part>: the retail frame for Video ("" prefix), its copy for Graphics. */
static frameDef_t *OptionsGfx_Find(frameDef_t *root, cstring_t prefix, cstring_t slot, cstring_t part) {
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

/* Every named retail frame of the copy becomes Graphics<name>: UI_FindFrame and UI_FindChildFrame answer with the
 * first frame of a name, and the map browser and the generated bindings look the Video page's frames up by name.
 * A popup names its menu, so that reference follows. Children named after templates keep their names. */
static void OptionsGfx_Rename(frameDef_t *panel) {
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
            OptionsGfx_Prefix(frame->Name, sizeof(frame->Name));
            if (frame->Type == FT_POPUPMENU) OptionsGfx_Prefix(frame->Popup.MenuFrame, sizeof(frame->Popup.MenuFrame));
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
        OptionsMenu_TakePlace(label[i], i ? step_label : res_label, i ? top_label : NULL, i ? label[i - 1] : NULL);
        OptionsMenu_TakePlace(back[i], i ? step_back : res_back, i ? top_back : NULL, i ? back[i - 1] : NULL);
    }
}

/* The Graphics tab sits where Sound was, below Video, and Sound one step further down; keyboard focus follows. */
static frameDef_t *OptionsGfx_BuildTab(OptionsMenu_t const *m) {
    frameDef_t *tab = UI_CloneFrameTree(m->SoundBackdrop, (frameDef_t *)m->SoundBackdrop->Parent), *button, *text;
    if (!tab) return NULL;
    snprintf(tab->Name, sizeof(tab->Name), "GraphicsBackdrop");
    OptionsMenu_TakePlace(tab, m->SoundBackdrop, NULL, NULL);
    OptionsMenu_TakePlace(m->SoundBackdrop, m->SoundBackdrop, m->VideoBackdrop, tab);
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

/* The Graphics tab and page, made once per load of the options FDF: a copy found by name means this load has them. */
static frameDef_t *OptionsGfx_Build(OptionsMenu_t const *m) {
    static cstring_t const unused[] = {
        "GammaLabel", "GammaDarkLabel", "GammaSlider", "GammaNotch", "GammaBrightLabel", "ResolutionLabel",
        "ResolutionBackdrop",
    };
    frameDef_t *panel = UI_FindFrame("GraphicsPanel"), *title;

    if (panel) return panel;
    if (!m->VideoPanel || !m->SoundBackdrop || !m->VideoBackdrop ||
        !(panel = UI_CloneFrameTree(m->VideoPanel, (frameDef_t *)m->VideoPanel->Parent)) || !OptionsGfx_BuildTab(m)) {
        mi.Printf("Options: no VideoPanel and SoundBackdrop to make the Graphics page from\n");
        return NULL;
    }
    snprintf(panel->Name, sizeof(panel->Name), "GraphicsPanel");
    OptionsGfx_Rename(panel);
    OptionsGfx_PlaceRows(panel);
    if ((title = OptionsGfx_Find(panel, OPTIONS_COPY, "VideoOptionsTitle", ""))) UI_SetText(title, "Graphics Options");
    FOR_LOOP(i, sizeof(unused) / sizeof(*unused)) {
        frameDef_t *frame = OptionsGfx_Find(panel, OPTIONS_COPY, unused[i], "");
        if (frame) UI_SetHidden(frame, true);
    }
    return panel;
}

/* Where the slider's "1.0" notch sits, as a share of its travel: the FDF hangs GammaNotch that far along it. */
static float OptionsGfx_GammaNotch(OptionsMenu_t const *m) {
    framePoint_t const *at = m->GammaNotch ? &m->GammaNotch->Points.x[FPP_MIN] : NULL;
    float const share = at && at->used && m->GammaSlider && m->GammaSlider->Width > 0 ? at->offset / m->GammaSlider->Width : 0;
    return share > 0 && share < 1 ? share : 0.5f;
}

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
    OptionsGfx_FillRows(m->VideoPanel, "", video_rows, sizeof(video_rows) / sizeof(*video_rows));
    if ((panel = OptionsGfx_Build(m)))
        OptionsGfx_FillRows(panel, OPTIONS_COPY, graphics_rows, sizeof(graphics_rows) / sizeof(*graphics_rows));
}
