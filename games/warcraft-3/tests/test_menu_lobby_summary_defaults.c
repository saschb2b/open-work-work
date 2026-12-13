/* The LAN lobby hides its Advanced Options summary while every option is at its default, as 1.29.2 does (#1277). */
#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "../common/game_options.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
void test_lobby_picture(bool hide);
void test_lobby_picture_free(void);
extern char captured_command[8192];

static bool lsd_summary_shown(void) {
    frameDef_t *root = UI_FindFrame("GameChatroom");
    frameDef_t const *box = UI_FindChildFrame(root, "AdvancedOptionsContainer");
    frameDef_t const *display = UI_FindChildFrame(box, "AdvancedOptionsDisplay");
    return box && !box->hidden && display && !display->hidden;
}

static void lsd_click(cstring_t name) {
    char result[256];

    T_ASSERT(UI_ClickFrame(name, 1, result, sizeof(result)));
    Cmd_ExecuteString(captured_command);
}

/* Opens the LAN create screen, toggles the named checkboxes and opens the lobby on a map; true if it shows the summary. */
static bool lsd_lobby(cstring_t first, cstring_t second) {
    Cmd_ExecuteString("menu_ingame");
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_lan_advanced 1");
    test_glue_tick(0);
    if (first) lsd_click(first);
    if (second) lsd_click(second);
    Cmd_ExecuteString("menu_game_setup_map \"Maps\\Pictures.w3x\"");
    test_glue_tick(667);
    test_glue_tick(1000);
    return lsd_summary_shown();
}

TEST(menu_lobby_summary, hidden_with_default_options) {
    menuImport_t saved = mi;

    test_glue_setup();
    test_lobby_picture(true);
    T_ASSERT(!lsd_lobby(NULL, NULL));
    T_EQ(AdvancedOptions_Bits(), WC3_GAME_OPTIONS_DEFAULT);
    /* Random Hero (off by default) shows it; so does unticking Lock Teams (on by default), as retail does. */
    T_ASSERT(lsd_lobby("RandomHeroCheckBox", NULL));
    T_ASSERT(lsd_lobby("RandomHeroCheckBox", "LockTeamsCheckBox"));
    T_ASSERT(!lsd_lobby("LockTeamsCheckBox", NULL));
    T_EQ(AdvancedOptions_Bits(), WC3_GAME_OPTIONS_DEFAULT);
    Cmd_ExecuteString("menu_ingame");
    test_lobby_picture_free();
    mi = saved;
}
