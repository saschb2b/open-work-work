/* #930. An open slot under a force has no player whose handicap the host could change. */
#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
extern char captured_command[8192];

TEST(menu_lobby_handicap, open_slot_waits_for_a_player) {
    menuImport_t saved = mi;
    frameDef_t *menu, *arrow;

    test_glue_setup();
    Cmd_ExecuteString("menu_host_lobby");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_game_setup_map \"Maps\\FixedSettings.w3m\"");
    Cmd_ExecuteString("menu_game_setup_slot_type 1 0");
    T_NOT_NULL(menu = UI_FindChildFrame(UI_FindFrame("CreateGamePlayerSlot1"), "HandicapMenu"));
    T_NOT_NULL(arrow = UI_FindChildFrame(menu, menu->Popup.ArrowFrame));
    T_ASSERT(menu->disabled && arrow->hidden);
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_slot_handicap 1 3");
    T_STREQ(captured_command, "");
    T_STREQ(UI_PopupTitleTextFrame(menu)->Text, "Fixture 100%");

    /* A free map still allows a computer's handicap (#572). */
    Cmd_ExecuteString("menu_game_setup_map \"Maps\\SlotList-plain.w3m\"");
    T_NOT_NULL(menu = UI_FindChildFrame(UI_FindFrame("CreateGamePlayerSlot1"), "HandicapMenu"));
    T_NOT_NULL(arrow = UI_FindChildFrame(menu, menu->Popup.ArrowFrame));
    T_ASSERT(menu->disabled && arrow->hidden);
    Cmd_ExecuteString("menu_game_setup_slot_type 1 3"); /* Computer (Normal) */
    T_ASSERT(!menu->disabled && !arrow->hidden);
    Cmd_ExecuteString("menu_game_setup_slot_handicap 1 3");
    T_STREQ(UI_PopupTitleTextFrame(menu)->Text, "Fixture 70%");
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
