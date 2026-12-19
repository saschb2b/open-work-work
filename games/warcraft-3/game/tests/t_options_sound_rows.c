#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_menu_options.h"

void setup_test_world(void);
bool opt_video_load(EscMenuOptionsPanel_t *o);

/* The frames of EscMenuOptionsPanel.fdf's SoundPanel that the Sound page copies, beside t_options_video.c's panel. */
static char const sound_rows_fdf[] =
    "Frame \"FRAME\" \"SoundPanel\" {\n"
    "  Frame \"GLUECHECKBOX\" \"SoundCheckBox\" { SetPoint TOPLEFT, \"EscMenuOptionsPanel\", TOPLEFT, 0.035, -0.05, }\n"
    "  Frame \"SLIDER\" \"SoundVolumeSlider\" { Width 0.125, SetPoint TOPLEFT, \"SoundCheckBox\", BOTTOMLEFT, 0.04, 0.0, }\n"
    "  Frame \"GLUECHECKBOX\" \"UnitCheckBox\" { SetPoint TOPLEFT, \"SoundCheckBox\", BOTTOMLEFT, 0.0, -0.05, }\n"
    "  Frame \"TEXT\" \"UnitLabel\" { SetPoint LEFT, \"UnitCheckBox\", RIGHT, 0.005, 0.0, }\n"
    "  Frame \"GLUECHECKBOX\" \"SubtitlesCheckBox\" { SetPoint TOPLEFT, \"UnitCheckBox\", BOTTOMLEFT, 0.0, 0.0, }\n"
    "  Frame \"TEXT\" \"SubtitlesLabel\" { SetPoint LEFT, \"SubtitlesCheckBox\", RIGHT, 0.005, 0.0, }\n"
    "  Frame \"GLUECHECKBOX\" \"EnviroCheckBox\" { SetPoint TOPLEFT, \"SubtitlesCheckBox\", BOTTOMLEFT, 0.0, -0.005, }\n"
    "  Frame \"TEXT\" \"EnviroLabel\" { SetPoint LEFT, \"EnviroCheckBox\", RIGHT, 0.005, 0.0, }\n"
    "  Frame \"GLUECHECKBOX\" \"PositionalCheckBox\" { SetPoint TOPLEFT, \"EnviroCheckBox\", BOTTOMLEFT, 0.0, 0.0, }\n"
    "  Frame \"TEXT\" \"PositionalLabel\" { SetPoint LEFT, \"PositionalCheckBox\", RIGHT, 0.005, 0.0, }\n"
    "}\n";

static bool sound_rows_load(EscMenuOptionsPanel_t *o) {
    char fdf[sizeof(sound_rows_fdf)];
    if (!opt_video_load(o)) return false;
    memcpy(fdf, sound_rows_fdf, sizeof(fdf)); /* the parser writes into its buffer */
    if (!UI_ParseFDF_Buffer("t_options_sound_rows.fdf", fdf)) return false;
    o->SoundPanel = UI_FindFrame("SoundPanel"), o->SoundVolumeSlider = UI_FindFrame("SoundVolumeSlider");
    o->UnitCheckBox = UI_FindFrame("UnitCheckBox"), o->UnitLabel = UI_FindFrame("UnitLabel");
    o->SubtitlesCheckBox = UI_FindFrame("SubtitlesCheckBox"), o->SubtitlesLabel = UI_FindFrame("SubtitlesLabel");
    o->EnviroCheckBox = UI_FindFrame("EnviroCheckBox"), o->EnviroLabel = UI_FindFrame("EnviroLabel");
    o->PositionalCheckBox = UI_FindFrame("PositionalCheckBox"), o->PositionalLabel = UI_FindFrame("PositionalLabel");
    return o->SoundPanel != NULL;
}

/* The page shows its own rows alone: one popup, Audio Mode's, and one text for each of the 7 rows, the 4 checkboxes
 * and the title. */
static void sound_rows_check(frameDef_t const *page) {
    frameDef_t const *tree[128];
    uint32_t const count = UI_CollectFrameTree(page, tree, 128);
    uint32_t popups = 0, texts = 0, sliders = 0;
    FOR_LOOP(i, count) {
        if (tree[i]->Type == FT_POPUPMENU) {
            popups++;
            T_STREQ(tree[i]->OnClick, UI_WINDOW_CVAR_POPUP_PREFIX "s_dynamics 0 1 2");
        }
        if (tree[i]->Parent != page) continue;
        texts += tree[i]->Type == FT_TEXT, sliders += tree[i]->Type == FT_SLIDER;
        T_ASSERT(!tree[i]->Text || (strcmp(tree[i]->Text, "FPS Display:") && strcmp(tree[i]->Text, "HDR:")));
    }
    T_EQ(popups, 1);
    T_EQ(sliders, 6);
    T_EQ(texts, 12);
}

/* The Sound page is a copy of VideoPanel, and UI_LoadHudMenu makes it after the Video page added FPS Display and HDR
 * below Occlusion. The copy hid retail's frames by name and so kept those two rows over its title and labels. */
TEST(wc3_options_sound, the_page_keeps_no_row_of_the_video_page) {
    EscMenuOptionsPanel_t const saved = hud.options;
    EscMenuOptionsPanel_t *o = &hud.options;
    setup_test_world();
    FOR_LOOP(video_first, 2) {
        T_ASSERT(sound_rows_load(o));
        if (video_first) UI_ConfigureGameMenuVideo(o);
        UI_ConfigureGameMenuSound(o);
        if (!video_first) UI_ConfigureGameMenuVideo(o);
        UI_SetGameMenuOptionsPage(o, MENU_OPTIONS_SOUND);
        sound_rows_check(o->SoundPanel);
        UI_ClearTemplates();
    }
    hud.options = saved;
}
#endif
