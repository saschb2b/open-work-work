#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
void setup_test_world(void);

/* The shape of EscMenuOptionsPanel.fdf's VideoPanel labels and popup and its SoundPanel (names and anchor chains; the
 * retail file is not in the fixture data). */
static char const opt_sound_fdf[] =
    "Frame \"FRAME\" \"EscMenuOptionsPanel\" {\n"
    "  Width 0.5, Height 0.4,\n"
    "  Frame \"FRAME\" \"VideoPanel\" {\n"
    "    Frame \"TEXT\" \"VideoTitleText\" { Text \"Video Options\", }\n"
    "    Frame \"TEXT\" \"GammaLabel\" { SetPoint TOPLEFT, \"EscMenuOptionsPanel\", TOPLEFT, 0.035, -0.05, }\n"
    "    Frame \"SLIDER\" \"GammaSlider\" { Width 0.125, SetPoint TOPLEFT, \"GammaLabel\", BOTTOMLEFT, 0.04, 0.0, }\n"
    "    Frame \"TEXT\" \"ParticlesLabel\" { SetPoint TOPLEFT, \"GammaLabel\", BOTTOMLEFT, 0.0, -0.03, }\n"
    "    Frame \"TEXT\" \"LightsLabel\" { SetPoint TOPLEFT, \"ParticlesLabel\", BOTTOMLEFT, 0.0, -0.0176, }\n"
    "    Frame \"TEXT\" \"ShadowsLabel\" { SetPoint TOPLEFT, \"LightsLabel\", BOTTOMLEFT, 0.0, -0.0176, }\n"
    "    Frame \"TEXT\" \"OcclusionLabel\" { SetPoint TOPLEFT, \"ShadowsLabel\", BOTTOMLEFT, 0.0, -0.0176, }\n"
    "    Frame \"TEXT\" \"ResolutionLabel\" { SetPoint TOPLEFT, \"OcclusionLabel\", BOTTOMLEFT, 0.0, -0.03, }\n"
    "    Frame \"TEXT\" \"ResolutionValue\" { SetPoint TOPRIGHT, \"ResolutionLabel\", TOPLEFT, 0.216, 0.0, }\n"
    "    Frame \"POPUPMENU\" \"EscOptionsParticlesMenu\" {\n"
    "      Width 0.1375, Height 0.0245, SetPoint LEFT, \"ParticlesLabel\", RIGHT, 0.037, 0.0,\n"
    "      PopupMenuFrame \"EscOptionsParticlesPopupMenuMenu\",\n"
    "      Frame \"MENU\" \"EscOptionsParticlesPopupMenuMenu\" { MenuItemHeight 0.02, MenuItem \"LOW\", -2, }\n"
    "    }\n"
    "  }\n"
    "  Frame \"FRAME\" \"SoundPanel\" {\n"
    "    Frame \"GLUECHECKBOX\" \"SoundCheckBox\" { SetPoint TOPLEFT, \"EscMenuOptionsPanel\", TOPLEFT, 0.035, -0.05, }\n"
    "    Frame \"SLIDER\" \"SoundVolumeSlider\" { Width 0.125, SetPoint TOPLEFT, \"SoundCheckBox\", BOTTOMLEFT, 0.04, 0.0, }\n"
    "    Frame \"GLUECHECKBOX\" \"UnitCheckBox\" { SetPoint TOPLEFT, \"SoundCheckBox\", BOTTOMLEFT, 0.0, -0.05, }\n"
    "    Frame \"TEXT\" \"UnitLabel\" { SetPoint LEFT, \"UnitCheckBox\", RIGHT, 0.005, 0.0, }\n"
    "    Frame \"GLUECHECKBOX\" \"SubtitlesCheckBox\" { SetPoint TOPLEFT, \"UnitCheckBox\", BOTTOMLEFT, 0.0, 0.0, }\n"
    "    Frame \"TEXT\" \"SubtitlesLabel\" { SetPoint LEFT, \"SubtitlesCheckBox\", RIGHT, 0.005, 0.0, }\n"
    "    Frame \"TEXT\" \"ProviderLabel\" { SetPoint TOPLEFT, \"SubtitlesCheckBox\", BOTTOMLEFT, 0.0, -0.004, }\n"
    "    Frame \"GLUECHECKBOX\" \"EnviroCheckBox\" { SetPoint TOPLEFT, \"ProviderLabel\", BOTTOMLEFT, 0.0, -0.005, }\n"
    "    Frame \"TEXT\" \"EnviroLabel\" { Text \"Environmental Effects\", SetPoint LEFT, \"EnviroCheckBox\", RIGHT, 0.005, 0.0, }\n"
    "    Frame \"GLUECHECKBOX\" \"PositionalCheckBox\" { SetPoint TOPLEFT, \"EnviroCheckBox\", BOTTOMLEFT, 0.0, 0.0, }\n"
    "    Frame \"TEXT\" \"PositionalLabel\" { Text \"3D Positional Audio\", SetPoint LEFT, \"PositionalCheckBox\", RIGHT, 0.005, 0.0, }\n"
    "  }\n"
    "}\n";

/* The shown frame under root whose action begins with `action`. */
static frameDef_t *opt_sound_action(frameDef_t const *root, cstring_t action) {
    frameDef_t const *tree[128];
    uint32_t const count = UI_CollectFrameTree(root, tree, 128);
    FOR_LOOP(i, count) if (!strncmp(tree[i]->OnClick, action, strlen(action))) return (frameDef_t *)tree[i];
    return NULL;
}

/* A window carries only shown frames and resolves an anchor only to one written before it (hud.c FindFrameNumber). */
static bool opt_sound_anchors_resolve(frameDef_t const *root) {
    frameDef_t const *tree[128];
    uint32_t const count = UI_CollectFrameTree(root, tree, 128);
    FOR_LOOP(i, count) FOR_LOOP(p, FPP_COUNT) {
        frameDef_t const *to[2] = { tree[i]->Points.x[p].relativeTo, tree[i]->Points.y[p].relativeTo };
        FOR_LOOP(k, 2) {
            bool found = !to[k] || to[k] == tree[i]->Parent;
            FOR_LOOP(j, i) found = found || tree[j] == to[k];
            if (!found) {
                fprintf(stderr, "t_options_sound: %s anchors on %s, not written before it\n", tree[i]->Name, to[k]->Name);
                return false;
            }
        }
    }
    return true;
}

static bool opt_sound_below(frameDef_t const *frame, frameDef_t const *above) {
    FOR_LOOP(i, FPP_COUNT) if (frame && frame->Points.y[i].used && frame->Points.y[i].relativeTo == above) return true;
    return false;
}

/* The text centred beside a checkbox: its label. */
static frameDef_t *opt_sound_label(frameDef_t const *root, frameDef_t const *box) {
    frameDef_t const *tree[128];
    uint32_t const count = UI_CollectFrameTree(root, tree, 128);
    FOR_LOOP(i, count) if (tree[i]->Type == FT_TEXT && tree[i]->Points.y[FPP_MID].used && tree[i]->Points.y[FPP_MID].relativeTo == box) return (frameDef_t *)tree[i];
    return NULL;
}

/* Esc, Options, Sound: the six volume sliders and Audio Mode in one labelled column, the main menu's four checkboxes
 * below them; each control names its client cvar, every anchor resolves in the window, and retail's page is hidden. */
TEST(wc3_options_sound, ingame_sound_rows_set_live_cvars) {
    static cstring_t const sliders[] = {
        "s_mastervolume", "s_musicvolume", "s_volume", "s_voicevolume", "s_ambientvolume", "s_uivolume",
    };
    EscMenuOptionsPanel_t old_options = hud.options, *o = &hud.options;
    char fdf[sizeof(opt_sound_fdf)], action[64];
    frameDef_t *page, *retail, *subs, *unit, *mono, *back, *mode, *prev = NULL;

    setup_test_world();
    UI_ClearTemplates();
    memcpy(fdf, opt_sound_fdf, sizeof(fdf)); /* the parser writes into its buffer */
    T_ASSERT(UI_ParseFDF_Buffer("t_options_sound.fdf", fdf));
    *o = (EscMenuOptionsPanel_t){
        .EscMenuOptionsPanel = UI_FindFrame("EscMenuOptionsPanel"), .VideoPanel = UI_FindFrame("VideoPanel"),
        .SoundPanel = retail = UI_FindFrame("SoundPanel"), .SoundVolumeSlider = UI_FindFrame("SoundVolumeSlider"),
        .UnitCheckBox = UI_FindFrame("UnitCheckBox"), .UnitLabel = UI_FindFrame("UnitLabel"),
        .SubtitlesCheckBox = UI_FindFrame("SubtitlesCheckBox"), .SubtitlesLabel = UI_FindFrame("SubtitlesLabel"),
        .ProviderLabel = UI_FindFrame("ProviderLabel"), .EnviroCheckBox = UI_FindFrame("EnviroCheckBox"),
        .PositionalCheckBox = UI_FindFrame("PositionalCheckBox"), .EnviroLabel = UI_FindFrame("EnviroLabel"),
        .PositionalLabel = UI_FindFrame("PositionalLabel"),
    };

    UI_ConfigureGameMenuSound(o);

    page = o->SoundPanel;
    T_ASSERT(page && page != retail && retail->hidden && !page->hidden);
    FOR_LOOP(i, sizeof(sliders) / sizeof(*sliders)) {
        frameDef_t *slider;
        snprintf(action, sizeof(action), UI_WINDOW_CVAR_SLIDER_PREFIX "%s", sliders[i]);
        slider = opt_sound_action(page, action);
        T_NOT_NULL(slider);
        if (!slider) continue;
        T_ASSERT(slider->Type == FT_SLIDER && !slider->hidden && !slider->disabled);
        T_ASSERT(slider != prev && slider->Points.x[FPP_MAX].relativeTo &&
                 slider->Points.x[FPP_MAX].relativeTo->Type == FT_TEXT); /* hangs from its own label */
        prev = slider;
    }
    mode = opt_sound_action(page, UI_WINDOW_CVAR_POPUP_PREFIX "s_dynamics");
    T_NOT_NULL(mode);
    if (mode) T_STREQ(mode->OnClick, UI_WINDOW_CVAR_POPUP_PREFIX "s_dynamics 0 1 2");
    subs = opt_sound_action(page, UI_WINDOW_CVAR_CHECKBOX_PREFIX "cl_subtitles");
    unit = opt_sound_action(page, UI_WINDOW_CVAR_CHECKBOX_PREFIX "s_responses");
    T_NOT_NULL(subs);
    T_NOT_NULL(unit);
    T_ASSERT(opt_sound_below(unit, subs));
    /* Mono Audio and Sound in Background, on retail's Environmental and Positional boxes, above Subtitles as in the
     * main menu. */
    mono = opt_sound_action(page, UI_WINDOW_CVAR_CHECKBOX_PREFIX "s_mono");
    back = opt_sound_action(page, UI_WINDOW_CVAR_CHECKBOX_PREFIX "s_background");
    T_ASSERT(mono && back && !mono->disabled && !back->disabled);
    T_ASSERT(opt_sound_below(back, mono) && opt_sound_below(subs, back));
    T_STREQ(opt_sound_label(page, mono) ? opt_sound_label(page, mono)->Text : "", "Mono Audio");
    T_STREQ(opt_sound_label(page, back) ? opt_sound_label(page, back)->Text : "", "Sound in Background");
    T_STREQ(UI_FindChildFrame(page, "VideoTitleText")->Text, "Sound Options");
    T_STREQ(UI_FindChildFrame(page, "ParticlesLabel")->Text, "Master:");
    T_ASSERT(UI_FindChildFrame(page, "EscOptionsParticlesMenu")->hidden && UI_FindChildFrame(page, "GammaSlider")->hidden);

    UI_SetGameMenuOptionsPage(o, MENU_OPTIONS_SOUND);
    T_ASSERT(opt_sound_anchors_resolve(o->EscMenuOptionsPanel));

    UI_ClearTemplates();
    hud.options = old_options;
}
#endif
