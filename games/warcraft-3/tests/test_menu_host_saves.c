/* test_menu_host_saves.c — the host's Host Keeps Saves (#2209, beyond 1.29.2). Open Work Work's own checkbox sits under
 * the Visibility popup on the LAN create screen, off by default, and the lobby publishes WC3_MAP_HOST_SAVES with the
 * other options; single player's custom game greys it out and never publishes it. The game's side is
 * game/tests/t_host_saves.c. */
#include <stdio.h>
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "common/game_options.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
extern char captured_command[8192];

static frameDef_t *mhs_pane(cstring_t name) { return UI_FindChildFrame(UI_FindFrame("AdvancedOptionsPane"), name); }

static int mhs_map_list(cstring_t path, cstring_t ext, string_t out, int size) {
    (void)path;
    if (strcmp(ext, ".w3m")) return 0;
    snprintf(out, size, "%s", "Maps\\Transport.w3m");
    return 1;
}

static void mhs_open_lan_create(void) {
    char result[256];
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    T_ASSERT(UI_ClickFrame("MapInfoButton", 1, result, sizeof(result)));
    Cmd_ExecuteString("menu_lan_advanced 1");
    test_glue_tick(0);
}

/* The checkbox is a copy of the Random Hero row under Visibility, off and enabled on the LAN screen; a click puts its
 * bit into the options the lobby publishes and a second click takes it out. */
TEST(menu_host_saves, the_lan_checkbox_starts_off_and_publishes_its_bit) {
    menuImport_t saved = mi;
    frameDef_t *box, *label;
    char result[256];

    test_glue_setup();
    mi.FS_GetFileList = mhs_map_list;
    mhs_open_lan_create();
    box = mhs_pane("HostKeepsSavesCheckBox"), label = mhs_pane("HostKeepsSavesLabel");
    T_NOT_NULL(box); T_NOT_NULL(label);
    if (!box || !label) { mi = saved; return; }
    T_STREQ(label->Text, "Host Keeps Saves:");
    T_ASSERT(!box->disabled && !box->CheckBox.Checked);
    T_EQ(AdvancedOptions_Bits() & WC3_MAP_HOST_SAVES, 0u);
    captured_command[0] = '\0';
    T_ASSERT(UI_ClickFrame("HostKeepsSavesCheckBox", 1, result, sizeof(result)));
    T_STREQ(captured_command, "menu_advanced_check 6");
    Cmd_ExecuteString(captured_command);
    T_ASSERT(box->CheckBox.Checked);
    T_EQ(AdvancedOptions_Bits() & WC3_MAP_HOST_SAVES, WC3_MAP_HOST_SAVES);
    test_glue_tick(0);
    T_ASSERT(UI_ClickFrame("HostKeepsSavesCheckBox", 1, result, sizeof(result)));
    Cmd_ExecuteString(captured_command);
    T_ASSERT(!box->CheckBox.Checked);
    T_EQ(AdvancedOptions_Bits(), WC3_GAME_OPTIONS_DEFAULT);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}

/* Single player saves on its own machine anyway: its custom game greys the checkbox out and its Start publishes no bit,
 * even when the LAN screen left it on. */
TEST(menu_host_saves, single_player_greys_it_out) {
    menuImport_t saved = mi;
    frameDef_t *box;
    char result[256];
    cstring_t options;
    unsigned published = 0;

    test_glue_setup();
    mi.FS_GetFileList = mhs_map_list;
    mhs_open_lan_create();
    T_ASSERT(UI_ClickFrame("HostKeepsSavesCheckBox", 1, result, sizeof(result)));
    Cmd_ExecuteString(captured_command);
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_single_player_skirmish");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_game_setup_advanced 1");
    test_glue_tick(0);
    box = mhs_pane("HostKeepsSavesCheckBox");
    T_NOT_NULL(box);
    if (box) T_ASSERT(box->disabled && !box->CheckBox.Checked);
    T_EQ(AdvancedOptions_Bits() & WC3_MAP_HOST_SAVES, 0u);
    Cmd_ExecuteString("menu_lan_select 0");
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_start");
    options = strstr(captured_command, "lobby_options ");
    T_NOT_NULL(options);
    if (options) T_ASSERT(sscanf(options, "lobby_options %x", &published) == 1 && !(published & WC3_MAP_HOST_SAVES));
    mhs_open_lan_create();
    T_ASSERT(UI_ClickFrame("HostKeepsSavesCheckBox", 1, result, sizeof(result)));
    Cmd_ExecuteString(captured_command); /* off again for the suite's later tests */
    T_EQ(AdvancedOptions_Bits(), WC3_GAME_OPTIONS_DEFAULT);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
