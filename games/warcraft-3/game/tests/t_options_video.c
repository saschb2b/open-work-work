#ifdef BZ_TESTS
/* Esc, Options, Video and Image Quality in a game: the values each control stores on the client. What stands on the
 * pages and how they are laid out is t_options_pages.c's. */
#include "test.h"
#include "t_options_dialog.h"

/* A control's whole action, its values in the order of the pop-up's list. */
static void ovd_sets(frameDef_t const *page, cstring_t cvar, cstring_t action) {
    frameDef_t const *control = opt_control(page, cvar);
    T_ASSERT(control && !control->disabled);
    if (control) T_STREQ(control->OnClick, action);
}

TEST(wc3_options_video, ingame_video_settings_set_live_cvars) {
    EscMenuOptionsPanel_t const *o = &hud.options;
    optDialog_t d;
    T_ASSERT(opt_dialog_begin(&d));
    opt_dialog_command(&d, "wc3_menu_options_video");
    T_ASSERT(!o->VideoPanel->hidden);
    /* Gamma's notch is r_gamma 1, a fifth of its travel here. */
    ovd_sets(o->VideoPanel, "r_gamma", UI_WINDOW_CVAR_SLIDER_PREFIX "r_gamma 0:0.5 0.2:1 1:2.2");
    ovd_sets(o->VideoPanel, "com_maxfps", UI_WINDOW_CVAR_POPUP_PREFIX "com_maxfps 30 60 64 120 144 165 240 0");
    ovd_sets(o->VideoPanel, "scr_showfps", UI_WINDOW_CVAR_POPUP_PREFIX "scr_showfps 0 1 2 3");
    ovd_sets(o->VideoPanel, "r_vsync", UI_WINDOW_CVAR_CHECKBOX_PREFIX "r_vsync");
    ovd_sets(o->VideoPanel, "r_hdr", UI_WINDOW_CVAR_CHECKBOX_PREFIX "r_hdr");
    frameDef_t const *limit = opt_control(o->VideoPanel, "com_maxfps"), *list = limit ? UI_PopupMenuFrame(limit) : NULL;
    T_ASSERT(list && list->Menu.ItemCount == 8);
    if (list) T_STREQ(list->Menu.Items[7].text, "Unlimited"); /* retail's order, no limit last */
    T_ASSERT(opt_below(opt_label(o->VideoPanel, "com_maxfps"), o->GammaLabel)); /* where retail's first row stood */
    opt_dialog_end(&d);
}

TEST(wc3_options_video, ingame_image_quality_settings_set_live_cvars) {
    EscMenuOptionsPanel_t const *o = &hud.options;
    optDialog_t d;
    T_ASSERT(opt_dialog_begin(&d));
    opt_dialog_command(&d, "wc3_menu_options_quality");
    frameDef_t const *page = UI_GameMenuOptionsPanel(o, MENU_OPTIONS_QUALITY);
    T_ASSERT(page && !page->hidden && o->VideoPanel->hidden);
    ovd_sets(page, "r_particles", UI_WINDOW_CVAR_POPUP_PREFIX "r_particles 0 1 2");
    ovd_sets(page, "r_unit_shadows", UI_WINDOW_CVAR_POPUP_PREFIX "r_unit_shadows 0 1 2");
    ovd_sets(page, "r_anisotropy", UI_WINDOW_CVAR_POPUP_PREFIX "r_anisotropy 1 2 4 8 16");
    ovd_sets(page, "r_sharpen", UI_WINDOW_CVAR_POPUP_PREFIX "r_sharpen 0 25 50 100");
    ovd_sets(page, "r_render_scale", UI_WINDOW_CVAR_POPUP_PREFIX "r_render_scale 100 90 80 75 67 50");
    ovd_sets(page, "r_upscale", UI_WINDOW_CVAR_CHECKBOX_PREFIX "r_upscale");
    ovd_sets(page, "r_lighting", UI_WINDOW_CVAR_CHECKBOX_PREFIX "r_lighting");
    ovd_sets(page, "r_water", UI_WINDOW_CVAR_CHECKBOX_PREFIX "r_water");
    ovd_sets(page, "r_fxaa", UI_WINDOW_CVAR_CHECKBOX_PREFIX "r_fxaa");
    /* FSR scales a smaller picture up, so it says something only right below the render scale. */
    T_ASSERT(opt_below(opt_control(page, "r_upscale"), opt_label(page, "r_render_scale")));
    opt_dialog_end(&d);
}
#endif
