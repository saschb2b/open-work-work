#ifdef BZ_TESTS
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_menu_options.h"

void setup_test_world(void);
bool opt_video_load(EscMenuOptionsPanel_t *o);

TEST(wc3_options_video, hdr_reuses_the_options_window_and_local_controls) {
    EscMenuOptionsPanel_t const saved = hud.options;
    EscMenuOptionsPanel_t *o = &hud.options;
    setup_test_world();
    T_ASSERT(opt_video_load(o));
    UI_ConfigureGameMenuVideo(o);
    frameDef_t *panel = UI_GameMenuCopiedPanel(o, "HDR");
    T_NOT_NULL(panel);
    if (panel) {
        T_STREQ(o->NetworkButton->OnClick, MENU_OPTIONS_PAGE_COMMAND "video hdr");
        frameDef_t *slider = UI_FindChildFrame(panel, "GammaSlider");
        T_NOT_NULL(slider);
        if (slider) T_ASSERT(strstr(slider->OnClick, UI_WINDOW_CVAR_SLIDER_PREFIX "r_hdr_peak ") == slider->OnClick);
        T_STREQ(UI_FindChildFrame(panel, "EscOptionsLightsMenu")->OnClick,
                UI_WINDOW_CVAR_POPUP_PREFIX "r_hdr_white 80 100 120 140 160 180 203 250");
        T_STREQ(UI_FindChildFrame(panel, "EscOptionsShadowsMenu")->OnClick,
                UI_WINDOW_CVAR_POPUP_PREFIX "r_hdr_calibrate 0 1 2 3");
        UI_SetGameMenuOptionsPage(o, MENU_OPTIONS_VIDEO);
        T_ASSERT(panel->hidden && !o->VideoPanel->hidden);
    }
    UI_ClearTemplates();
    hud.options = saved;
}
#endif
