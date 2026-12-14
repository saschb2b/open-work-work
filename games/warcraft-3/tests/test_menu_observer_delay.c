/* test_menu_observer_delay.c — the host's Observer Delay (issue #1261, beyond 1.29.2): Open Work Work's own popup
 * under Join In Progress on the LAN create screen, greyed until that checkbox is on, with the rows None, 1, 2 and
 * 5 Minutes; the lobby publishes the row in WC3_MAP_OBSERVERS_DELAY, and only while Join In Progress is on. The game's
 * side is game/tests/t_observer_delay.c, the server's test_server_observer_delay.c. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "common/game_options.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
extern char captured_command[8192];

static frameDef_t *mod_pane(cstring_t name) { return UI_FindChildFrame(UI_FindFrame("AdvancedOptionsPane"), name); }

static int mod_map_list(cstring_t path, cstring_t ext, string_t out, int size) {
    (void)path;
    if (strcmp(ext, ".w3m")) return 0;
    snprintf(out, size, "%s", "Maps\\Transport.w3m");
    return 1;
}

/* Whether `frame` hangs off `other` (Visibility now sits under the Observer Delay row). */
static bool mod_anchored(frameDef_t const *frame, frameDef_t const *other) {
    FOR_LOOP(i, FPP_COUNT) if (frame->Points.x[i].relativeTo == other || frame->Points.y[i].relativeTo == other) return true;
    return false;
}

static uint32_t mod_row(void) { return (AdvancedOptions_Bits() & WC3_MAP_OBSERVERS_DELAY) >> WC3_MAP_OBSERVERS_DELAY_SHIFT; }

TEST(menu_observer_delay, the_popup_follows_join_in_progress_and_the_lobby_publishes_its_row) {
    menuImport_t saved = mi;
    frameDef_t *popup, *menu, *label, *visibility;
    char result[256];

    test_glue_setup();
    mi.FS_GetFileList = mod_map_list;
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    T_ASSERT(UI_ClickFrame("MapInfoButton", 1, result, sizeof(result)));
    Cmd_ExecuteString("menu_lan_advanced 1");
    test_glue_tick(0);
    popup = mod_pane("ObserverDelayMenu"), label = mod_pane("ObserverDelayLabel");
    menu = popup ? UI_PopupMenuFrame(popup) : NULL;
    visibility = mod_pane("MapVisibilityLabel");
    T_NOT_NULL(popup); T_NOT_NULL(menu); T_NOT_NULL(label); T_NOT_NULL(visibility);
    if (!popup || !menu || !label || !visibility) { mi = saved; return; }
    T_STREQ(label->Text, "Observer Delay:");
    T_STREQ(menu->Name, "ObserverDelayPopupMenuMenu"); /* its own, not Visibility's */
    T_EQ(menu->Menu.ItemCount, 4u);
    T_STREQ(menu->Menu.Items[0].text, "None"); T_STREQ(menu->Menu.Items[3].text, "5 Minutes");
    T_STREQ(UI_PopupTitleTextFrame(popup)->Text, "None");
    T_ASSERT(mod_anchored(visibility, label));
    T_ASSERT(popup->disabled); /* Join In Progress off */
    Cmd_ExecuteString("menu_advanced_observers 0"); /* Full Observers */
    T_ASSERT(popup->disabled);
    test_glue_tick(0);
    T_ASSERT(UI_ClickFrame("JoinInProgressCheckBox", 1, result, sizeof(result)));
    Cmd_ExecuteString(captured_command);
    T_ASSERT(!popup->disabled);
    T_EQ(mod_row(), 0u);
    Cmd_ExecuteString("menu_advanced_delay 1");
    T_EQ(mod_row(), 1u);
    test_glue_tick(0);
    T_STREQ(UI_PopupTitleTextFrame(popup)->Text, "1 Minute");
    Cmd_ExecuteString("menu_advanced_observers 1"); /* Observers on Defeat: no late observers, no delay */
    T_ASSERT(popup->disabled);
    T_EQ(AdvancedOptions_Bits() & (WC3_MAP_OBSERVERS_JOIN | WC3_MAP_OBSERVERS_DELAY), 0u);
    Cmd_ExecuteString("menu_advanced_observers 0");
    T_ASSERT(!popup->disabled);
    T_EQ(mod_row(), 1u); /* the host's row comes back with Join In Progress */
    Cmd_ExecuteString("menu_advanced_delay 0");
    test_glue_tick(0);
    T_ASSERT(UI_ClickFrame("JoinInProgressCheckBox", 1, result, sizeof(result)));
    Cmd_ExecuteString(captured_command);
    Cmd_ExecuteString("menu_advanced_observers 3"); /* back to No Observers for the suite's later tests */
    T_EQ(AdvancedOptions_Bits(), WC3_GAME_OPTIONS_DEFAULT);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
