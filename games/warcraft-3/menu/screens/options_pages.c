/*
 * menu/screens/options_graphics.c — the Video page's rows below Display and the pages retail does not have: Graphics,
 * Interface and Multiplayer (docs/video-and-graphics-options.md#options-rows).
 *
 * Retail Video's seven popup rows (Model Detail to Occlusion) set nothing a modern renderer has, so their frames
 * carry settings that do: Video holds the display settings (frame rate, VSync, render scale, upscaling), Graphics
 * the image settings (particles, shadows, anti-aliasing, texture filtering, sharpening), Interface the client's
 * Gameplay popups (gameplay_rows). OptionsMenu.fdf has none of the pages, so their parts are copies of retail frames:
 * each tab is SoundBackdrop placed where Sound was, with Sound moved one step down. Graphics and Interface are VideoPanel
 * with its rows moved up into the Display row's slot; Multiplayer, which has checkboxes, is made of the Gameplay page's
 * rows (common/multiplayer_options.h). Every position and spacing still comes from the FDF.
 */
#include "../menu_screen.h"
#include "options_local.h"
#include "common/multiplayer_options.h"

/* A page behind a copy of the Sound tab: its panel is <prefix>Panel, its tab <prefix>Backdrop and <prefix>Button. One
 * with popup rows is a copy of VideoPanel, its frames <prefix><name>; without, its lines are multiplayer_lines. Owned by
 * this file; OptionsMenu_InitRows builds and fills each. */
typedef struct {
    cstring_t prefix, title, tab, key, command;
    optionsRow_t const *rows; /* NULL on the Multiplayer page */
    uint32_t count;
} optionsGfxPage_t;

/* VideoPanel's popup rows from the top; row N of a page goes into slot N. */
cstring_t const opt_slots[OPT_SLOTS] = {
    "ModelDetail", "AnimQuality", "TextureQuality", "Particles", "Lights", "Shadows", "Occlusion",
};

/* The copied pages, their tabs in this order between Video and Sound (docs/video-and-graphics-options.md#options-rows).
 * Interface carries the client's Gameplay popups (gameplay_rows): below Game Port they ran past the panel (#1214). */
static optionsGfxPage_t const opt_pages[] = {
    { "Graphics", "Graphics Options", "Graphics", "R", "menu_options_graphics", graphics_rows, GRAPHICS_ROW_COUNT },
    { "Interface", "Interface Options", "Interface", "I", "menu_options_interface", gameplay_rows, GAMEPLAY_ROW_COUNT },
    { "Multiplayer", "Multiplayer Options", "Multiplayer", "M", "menu_options_multiplayer", NULL, 0 },
};

_Static_assert(VIDEO_ROW_COUNT <= OPT_SLOTS, "the Video page has seven popup rows");
_Static_assert(GRAPHICS_ROW_COUNT <= OPT_SLOTS, "the Graphics page has seven rows");
_Static_assert(GAMEPLAY_ROW_COUNT <= OPT_SLOTS, "the Interface page has seven rows: an eighth needs a page of its own");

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
void OptionsGfx_PlaceRows(frameDef_t *panel, cstring_t prefix) {
    frameDef_t *label[OPT_SLOTS], *back[OPT_SLOTS];
    frameDef_t const *res_label = OptionsGfx_Find(panel, prefix, "Resolution", "Label");
    frameDef_t const *res_back = OptionsGfx_Find(panel, prefix, "Resolution", "Backdrop");
    frameDef_t const *step_label = OptionsGfx_Find(panel, prefix, "AnimQuality", "Label");
    frameDef_t const *step_back = OptionsGfx_Find(panel, prefix, "AnimQuality", "Backdrop");
    frameDef_t const *top_label = OptionsGfx_Find(panel, prefix, "ModelDetail", "Label");
    frameDef_t const *top_back = OptionsGfx_Find(panel, prefix, "ModelDetail", "Backdrop");

    FOR_LOOP(i, OPT_SLOTS) {
        label[i] = OptionsGfx_Find(panel, prefix, opt_slots[i], "Label");
        back[i] = OptionsGfx_Find(panel, prefix, opt_slots[i], "Backdrop");
        UI_TakePlace(label[i], i ? step_label : res_label, i ? top_label : NULL, i ? label[i - 1] : NULL);
        UI_TakePlace(back[i], i ? step_back : res_back, i ? top_back : NULL, i ? back[i - 1] : NULL);
    }
}

/* A page's tab sits where Sound was, below `above` (Video's tab, then the page before), and Sound one step further
 * down; keyboard focus runs above, the tab, Sound. */
static frameDef_t *OptionsGfx_BuildTab(OptionsMenu_t const *m, optionsGfxPage_t const *page, frameDef_t *above) {
    frameDef_t *tab = UI_CloneFrameTree(m->SoundBackdrop, (frameDef_t *)m->SoundBackdrop->Parent), *button, *text;
    frameDef_t *prev = UI_FindChildFrameType(above, FT_GLUETEXTBUTTON);
    if (!tab) return NULL;
    snprintf(tab->Name, sizeof(tab->Name), "%sBackdrop", page->prefix);
    UI_TakePlace(tab, m->SoundBackdrop, NULL, NULL);
    UI_TakePlace(m->SoundBackdrop, m->SoundBackdrop, above, tab);
    if ((button = UI_FindChildFrame(tab, "SoundButton"))) {
        snprintf(button->Name, sizeof(button->Name), "%sButton", page->prefix);
        snprintf(button->Control.ShortcutKey, sizeof(button->Control.ShortcutKey), "%s", page->key);
        snprintf(button->Control.TabFocusNext, sizeof(button->Control.TabFocusNext), "SoundButton");
        UI_SetOnClick(button, "%s", page->command);
        if (button->TextStorage[0] && (text = UI_FindChildFrame(button, button->TextStorage)))
            UI_SetText(text, "%s", page->tab);
        if (prev) snprintf(prev->Control.TabFocusNext, sizeof(prev->Control.TabFocusNext), "%s", button->Name);
    }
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

/* The Multiplayer page: the Gameplay page's title, words and checkboxes, a row below the last as Subgroup order is below
 * Enhanced Tooltips, a group below the last as Game Port is below the checkboxes. */
static frameDef_t *OptionsGfx_BuildLines(OptionsMenu_t const *m, optionsGfxPage_t const *page) {
    optionsLineArt_t const art = {
        .title = m->GameplayOptionsTitle, .label = m->TooltipsLabel,
        .kind = {
            [OPTL_HEADING] = { m->MouseScrollLabel, m->GamePortLabel, m->AutosaveReplayCheckBox },
            [OPTL_CHECK] = { m->TooltipsCheckBox, m->SubgroupCheckBox, m->TooltipsCheckBox },
            [OPTL_NOTE] = { m->MouseScrollSlowLabel, m->GamePortLabel, m->AutosaveReplayCheckBox },
        },
    };
    frameDef_t *panel = UI_Spawn(FT_FRAME, (frameDef_t *)m->VideoPanel->Parent);
    if (!panel) return NULL;
    snprintf(panel->Name, sizeof(panel->Name), "%sPanel", page->prefix);
    if (OptionsLine_BuildPage(panel, &art, page->title)) return panel;
    UI_FreeFrameTree(panel);
    return NULL;
}

/* The retail column of tabs starts too low for a sixth above OK, so it starts one tab higher, as the box behind it does
 * (UI_GLUE_OPTIONS_TALL): Video takes Gameplay's place, and Gameplay hangs above Video as Video hung below it. */
static void OptionsGfx_RaiseTabs(OptionsMenu_t const *m) {
    float const x = m->VideoBackdrop->SetPoint.x, y = m->VideoBackdrop->SetPoint.y;
    UI_TakePlace(m->VideoBackdrop, m->GameplayBackdrop, NULL, NULL);
    m->GameplayBackdrop->AnyPointsSet = false;
    UI_SetPoint(m->GameplayBackdrop, FRAMEPOINT_BOTTOMRIGHT, m->VideoBackdrop, FRAMEPOINT_TOPRIGHT, -x, -y);
}

/* A page's tab and panel, made once per load of the options FDF: a copy found by name means this load has them. */
static frameDef_t *OptionsGfx_Build(OptionsMenu_t const *m, optionsGfxPage_t const *page, frameDef_t *above) {
    char name[sizeof(((frameDef_t *)0)->Name)];
    frameDef_t *panel, *title;
    snprintf(name, sizeof(name), "%sPanel", page->prefix);
    if ((panel = UI_FindFrame(name))) return panel;
    if (m->VideoPanel && m->SoundBackdrop && above)
        panel = page->rows ? OptionsGfx_CopyVideoPanel(m, page->prefix, (frameDef_t *)m->VideoPanel->Parent) : OptionsGfx_BuildLines(m, page);
    if (!panel || !OptionsGfx_BuildTab(m, page, above)) {
        mi.Printf("Options: no VideoPanel and SoundBackdrop to make the %s page from\n", page->prefix);
        return NULL;
    }
    if (!page->rows) {
        OptionsGfx_RaiseTabs(m);
        return panel;
    }
    OptionsGfx_PlaceRows(panel, page->prefix);
    if ((title = OptionsGfx_Find(panel, page->prefix, "VideoOptionsTitle", ""))) UI_SetText(title, "%s", page->title);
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

/* Video's gamma and rows below Display, the copied pages (built if this load has none), and each popup's value; the
 * Multiplayer page's boxes are read with the other pages' (options_gameplay_sound.c). */
void OptionsMenu_InitRows(OptionsMenu_t const *m) {
    char name[sizeof(((frameDef_t *)0)->Name)];
    frameDef_t *above = m->VideoBackdrop, *panel;
    OptionsGfx_InitGamma(m);
    OptionsGfx_FillRows(m->VideoPanel, "", video_rows, VIDEO_ROW_COUNT);
    FOR_LOOP(i, sizeof(opt_pages) / sizeof(*opt_pages)) {
        if (!(panel = OptionsGfx_Build(m, &opt_pages[i], above))) return;
        if (opt_pages[i].rows) OptionsGfx_FillRows(panel, opt_pages[i].prefix, opt_pages[i].rows, opt_pages[i].count);
        snprintf(name, sizeof(name), "%sBackdrop", opt_pages[i].prefix);
        above = UI_FindFrame(name);
    }
}
