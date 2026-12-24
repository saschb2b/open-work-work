/* Exercise live menu layout and input through the same canvas change as a window resize. */
#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
void test_glue_resize(size2_t window);
viewDef_t const *test_glue_view(void);
extern char captured_command[8192];

static rect_t wide_rect(cstring_t name) {
    rect_t rect = {0};
    T_ASSERT(UI_FrameLaidOutRect(UI_FindFrame(name), &rect));
    return rect;
}

/* The background can crop vertically, but the menu itself must span the display. */
static void wide_camera(float height) {
    rect_t const port = test_glue_view()->viewport;
    T_FEQ(port.x, 0, 0.0001f);
    T_FEQ(port.w, 1, 0.0001f);
    T_FEQ(port.h, height, 0.0001f);
    T_FEQ(port.y + 0.75f * port.h, 0.75f, 0.0001f);
}

TEST(menu_widescreen, cameras_cover_ultrawide_without_exposing_model_edges) {
    menuImport_t saved = mi;
    test_glue_setup();
    Cmd_ExecuteString("menu_main");
    test_glue_tick(1000);
    wide_camera(1);
    test_glue_resize((size2_t){3840, 1080});
    test_glue_tick(16);
    wide_camera(1.5f);
    T_FEQ(wide_rect("MainMenuFrame").w, 0.6f * 32 / 9, 0.0001f);
    Cmd_ExecuteString("menu_single_player_campaign");
    test_glue_tick(667);
    test_glue_tick(1000);
    wide_camera(2.370370f);
    test_glue_resize((size2_t){1200, 800});
    test_glue_tick(16);
    wide_camera(1);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

TEST(menu_widescreen, campaign_labels_keep_their_shadows_over_bright_scenery) {
    menuImport_t saved = mi;
    test_glue_setup();
    test_glue_resize((size2_t){1920, 1080});
    Cmd_ExecuteString("menu_single_player_campaign");
    test_glue_tick(1000);
    frameDef_t *label = UI_FindFrame("CampaignListBoxRow0Label");
    T_NOT_NULL(label);
    if (label) {
        rect_t rect = wide_rect(label->Name);
        drawText_t text = UI_FrameText(label, &rect);
        T_ASSERT(text.shadowColor.a > 0);
        T_EQ(text.shadowColor.a, label->Font.ShadowColor.a);
        T_FEQ(text.shadowOffset.x, 0.0008f, 0.00001f); /* 0.001 of the 4:3 screen's width and height (#2987) */
        T_FEQ(text.shadowOffset.y, 0.0006f, 0.00001f);
        frameDef_t plain = *label;
        plain.Font.ShadowColor.a = 0;
        T_EQ(UI_FrameText(&plain, &rect).shadowColor.a, 0);
    }
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

TEST(menu_widescreen, options_keeps_controls_on_their_panels_through_resize) {
    menuImport_t saved = mi;
    size2_t const sizes[] = {{1280, 800}, {2560, 1080}, {1280, 720}, {1280, 1024}, {1024, 768}};
    test_glue_setup();
    Cmd_ExecuteString("menu_options");
    test_glue_tick(1000);
    rect_t const left = wide_rect("MouseScrollLabel"), right = wide_rect("VideoButton");
    FOR_LOOP(i, sizeof(sizes) / sizeof(sizes[0])) {
        test_glue_resize(sizes[i]);
        test_glue_tick(16);
        float const width = UI_GetSceneRect().w;
        rect_t const button = wide_rect("VideoButton");
        T_FEQ(wide_rect("MouseScrollLabel").x, left.x, 0.0001f);
        T_FEQ(width - button.x, UI_BASE_WIDTH - right.x, 0.0001f);
        T_FEQ(button.w, right.w, 0.0001f);
        T_FEQ(button.h, right.h, 0.0001f);
        int const x = (int)((right.x + right.w / 2 + width - UI_BASE_WIDTH) * sizes[i].width / width);
        int const y = (int)((right.y + right.h / 2) * sizes[i].height / UI_BASE_HEIGHT);
        captured_command[0] = 0;
        M_MouseEvent(MENU_MOUSE_DOWN, x, y, 1, 0);
        M_MouseEvent(MENU_MOUSE_UP, x, y, 1, 0);
        T_STREQ(captured_command, "menu_options_video");
    }
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

TEST(menu_widescreen, quit_dialog_stays_centered_and_dims_the_whole_menu) {
    menuImport_t saved = mi;
    test_glue_setup();
    test_glue_resize((size2_t){2560, 1080});
    Cmd_ExecuteString("menu_main");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_quit");
    test_glue_tick(16);
    float const width = UI_GetSceneRect().w;
    rect_t const modal = wide_rect("MainMenuQuitModal"), dialog = wide_rect("DialogWar3");
    T_FEQ(modal.x, 0, 0.0001f);
    T_FEQ(modal.w, width, 0.0001f);
    T_FEQ(dialog.x + dialog.w / 2, width / 2, 0.0001f);
    T_FEQ(dialog.w, 0.4f, 0.0001f);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
