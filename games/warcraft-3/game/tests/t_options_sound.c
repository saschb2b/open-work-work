#ifdef BZ_TESTS
/* Esc, Options, Sound in a game: six volumes, Audio Mode and four checkboxes, the main menu's settings but Output Device,
 * which a server cannot list. */
#include "test.h"
#include "t_options_dialog.h"

TEST(wc3_options_sound, ingame_sound_settings_set_live_cvars) {
    static struct { cstring_t cvar, words; } const want[] = {
        { "s_mastervolume", "Master:" }, { "s_musicvolume", "Music:" }, { "s_volume", "Sound Effects:" },
        { "s_voicevolume", "Voice:" }, { "s_ambientvolume", "Ambience:" }, { "s_uivolume", "Interface:" },
    };
    EscMenuOptionsPanel_t const *o = &hud.options;
    frameDef_t const *above = NULL;
    optDialog_t d;
    char action[64];

    T_ASSERT(opt_dialog_begin(&d));
    opt_dialog_command(&d, "wc3_menu_options_sound");
    T_ASSERT(!o->SoundPanel->hidden && o->VideoPanel->hidden);
    FOR_LOOP(i, sizeof(want) / sizeof(*want)) {
        frameDef_t const *slider = opt_control(o->SoundPanel, want[i].cvar);
        T_ASSERT(slider && slider->Type == FT_SLIDER && !slider->disabled);
        if (!slider) continue;
        snprintf(action, sizeof(action), UI_WINDOW_CVAR_SLIDER_PREFIX "%s", want[i].cvar); /* no scale: 0 to 1 */
        T_STREQ(slider->OnClick, action);
        frameDef_t const *words = opt_label(o->SoundPanel, want[i].cvar);
        T_STREQ(words ? words->Text : "", want[i].words);
        T_ASSERT(!above || opt_below(words, above));
        above = words;
    }
    T_ASSERT(opt_action(o->SoundPanel, UI_WINDOW_CVAR_POPUP_PREFIX "s_dynamics 0 1 2"));
    T_ASSERT(opt_action(o->SoundPanel, UI_WINDOW_CVAR_CHECKBOX_PREFIX "s_mono"));
    T_ASSERT(opt_below(opt_control(o->SoundPanel, "s_background"), opt_control(o->SoundPanel, "s_mono")));
    T_ASSERT(opt_below(opt_control(o->SoundPanel, "cl_subtitles"), opt_control(o->SoundPanel, "s_background")));
    T_ASSERT(opt_below(opt_control(o->SoundPanel, "s_responses"), opt_control(o->SoundPanel, "cl_subtitles")));
    T_ASSERT(!opt_control(o->SoundPanel, "s_device"));
    opt_dialog_end(&d);
}

/* The page shows its own rows alone: retail's title, a label for each of the 7 rows and the words of the 4 checkboxes.
 * Rows of the Video page once stood over its title (issue #3040), and retail's own set 2002's driver switches. */
TEST(wc3_options_sound, the_page_keeps_no_other_row) {
    EscMenuOptionsPanel_t const *o = &hud.options;
    frameDef_t const *tree[OPT_DIALOG_TREE];
    uint32_t popups = 0, texts = 0, sliders = 0, boxes = 0;
    optDialog_t d;

    T_ASSERT(opt_dialog_begin(&d));
    opt_dialog_command(&d, "wc3_menu_options_sound");
    uint32_t const count = UI_CollectFrameTree(o->SoundPanel, tree, OPT_DIALOG_TREE);
    FOR_LOOP(i, MIN(count, OPT_DIALOG_TREE)) {
        if (tree[i]->Parent != o->SoundPanel) continue;
        popups += tree[i]->Type == FT_POPUPMENU, sliders += tree[i]->Type == FT_SLIDER;
        texts += tree[i]->Type == FT_TEXT, boxes += tree[i]->Type == FT_GLUECHECKBOX;
    }
    T_EQ(popups, 1);
    T_EQ(sliders, 6);
    T_EQ(boxes, 4);
    T_EQ(texts, 12);
    T_ASSERT(!o->SoundTitleText->hidden && o->SoundVolumeSlider->hidden && o->SoundCheckBox->hidden && o->EnviroCheckBox->hidden);
    opt_dialog_end(&d);
}
#endif
