/* The LAN lobby's map panel, as seen on WarChasers with Full Observers (#1011). */
#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
void test_lobby_picture(bool hide);
void test_lobby_picture_free(void);
extern char captured_command[8192];

static cstring_t summary_text(frameDef_t *display, cstring_t name) {
    frameDef_t const *value = display ? UI_FindChildFrame(display, name) : NULL;
    return value && !value->hidden ? value->Text : "";
}

TEST(menu_lobby_summary, hidden_preview_and_host_options) {
    menuImport_t saved = mi;
    frameDef_t *root, *image, *display;
    rect_t panel, label, value;
    char result[256];

    test_glue_setup();
    test_lobby_picture(true);
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_lan_advanced 1");
    test_glue_tick(0);
    T_ASSERT(UI_ClickFrame("AdvSharedControlCheckBox", 1, result, sizeof(result)));
    Cmd_ExecuteString(captured_command);
    Cmd_ExecuteString("menu_advanced_observers 0");
    Cmd_ExecuteString("menu_game_setup_map \"Maps\\Pictures.w3x\"");
    test_glue_tick(667);
    test_glue_tick(1000);
    root = UI_FindFrame("GameChatroom");
    image = UI_FindChildFrame(root, "MinimapImage");
    T_ASSERT(image && !image->hidden);
    if (image && !image->hidden) T_STREQ(UI_TextureName(image->Texture.Image), "UI\\Widgets\\Glues\\Minimap-Unknown.blp");
    display = UI_FindChildFrame(UI_FindChildFrame(root, "AdvancedOptionsContainer"), "AdvancedOptionsDisplay");
    T_ASSERT(display && !display->hidden);
    T_STREQ(summary_text(display, "LockTeamsValue"), "Fixture Yes");
    T_STREQ(summary_text(display, "TeamsTogetherValue"), "Fixture Yes");
    T_STREQ(summary_text(display, "AdvSharedControlValue"), "Fixture Yes");
    T_STREQ(summary_text(display, "RandomRacesValue"), "Fixture No");
    T_STREQ(summary_text(display, "RandomHeroValue"), "Fixture No");
    T_STREQ(summary_text(display, "ObserversValue"), "Fixture Full Observers");
    T_STREQ(summary_text(display, "MapVisibilityValue"), "Fixture Default Visibility");
    UI_DrawFrame(root);
    T_ASSERT(UI_FrameLaidOutRect(UI_FindChildFrame(root, "AdvancedOptionsContainer"), &panel));
    T_ASSERT(UI_FrameLaidOutRect(UI_FindChildFrame(display, "LockTeamsLabel"), &label));
    T_ASSERT(UI_FrameLaidOutRect(UI_FindChildFrame(display, "LockTeamsValue"), &value));
    T_FEQ(label.x, panel.x, 0.0001f);
    T_FEQ(label.y, panel.y + 0.02f, 0.0001f);
    T_FEQ(value.y, label.y, 0.0001f);
    T_FEQ(value.w, panel.w, 0.0001f);

    test_lobby_picture(false);
    Cmd_ExecuteString("menu_game_setup_map \"Maps\\Pictures.w3x\"");
    T_ASSERT(image && !image->hidden);
    if (image && !image->hidden) T_STREQ(UI_TextureName(image->Texture.Image), "Maps\\Pictures.w3x\\war3mapPreview.tga");
    Cmd_ExecuteString("menu_ingame");
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_lan_advanced 1");
    test_glue_tick(0);
    T_ASSERT(UI_ClickFrame("AdvSharedControlCheckBox", 1, result, sizeof(result)));
    Cmd_ExecuteString(captured_command);
    Cmd_ExecuteString("menu_advanced_observers 3");
    Cmd_ExecuteString("menu_ingame");
    test_lobby_picture_free();
    mi = saved;
}
