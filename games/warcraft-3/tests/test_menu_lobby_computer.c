/* WarChasers (#1028): the host can replace a computer added to a User slot, but cannot handicap it. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
extern char captured_command[8192];

TEST(menu_lobby_computer, fixed_user_slot_keeps_its_name_popup) {
    menuImport_t saved = mi;
    frameDef_t *row, *name, *handicap, *host;

    test_glue_setup();
    Cmd_ExecuteString("menu_host_lobby");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_game_setup_map \"Maps\\FixedSettings.w3m\"");
    row = UI_FindFrame("CreateGamePlayerSlot1");
    name = UI_FindChildFrame(row, "NameMenu");
    handicap = UI_FindChildFrame(row, "HandicapMenu");
    host = UI_FindChildFrame(UI_FindFrame("CreateGamePlayerSlot0"), "HandicapMenu");
    T_ASSERT(!host->disabled && !UI_FindChildFrame(host, host->Popup.ArrowFrame)->hidden);
    Cmd_ExecuteString("menu_game_setup_slot_handicap 0 3");
    T_STREQ(UI_PopupTitleTextFrame(host)->Text, "Fixture 70%");
    /* A computer must not inherit a handicap set while the slot was Closed (#1052). */
    Cmd_ExecuteString("menu_game_setup_slot_type 1 1");
    T_ASSERT(handicap->disabled && UI_FindChildFrame(handicap, handicap->Popup.ArrowFrame)->hidden);
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_slot_handicap 1 3");
    T_STREQ(captured_command, "");
    Cmd_ExecuteString("menu_game_setup_slot_type 1 2");
    T_STREQ(UI_PopupTitleTextFrame(handicap)->Text, "Fixture 100%");
    T_ASSERT(!name->disabled && !UI_FindChildFrame(name, name->Popup.ArrowFrame)->hidden);
    T_STREQ(UI_PopupTitleTextFrame(name)->Text, "Fixture Computer (Easy)");
    T_ASSERT(handicap->disabled);
    T_ASSERT(UI_FindChildFrame(handicap, handicap->Popup.ArrowFrame)->hidden);
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_slot_handicap 1 2");
    T_STREQ(captured_command, "");
    T_STREQ(UI_PopupTitleTextFrame(handicap)->Text, "Fixture 100%");
    Cmd_ExecuteString("menu_game_setup_slot_type 1 0");
    T_NOT_NULL(strstr(captured_command, "lobby_slot 1 1 1 0 "));
    /* A race-selectable seat still offers the race to a computer, but only once occupied. */
    row = UI_FindChildFrame(UI_FindFrame("CreateGamePlayerSlot0"), "RaceMenu");
    Cmd_ExecuteString("menu_game_setup_slot_type 0 1");
    T_ASSERT(row->disabled && UI_FindChildFrame(row, row->Popup.ArrowFrame)->hidden);
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_slot_race 0 1");
    T_STREQ(captured_command, "");
    Cmd_ExecuteString("menu_game_setup_slot_type 0 2");
    T_ASSERT(!row->disabled && !UI_FindChildFrame(row, row->Popup.ArrowFrame)->hidden);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
