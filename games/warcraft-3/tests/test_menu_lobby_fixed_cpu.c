/* The WarChasers LAN host can pick the map computer's race only (#1010). */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
extern char captured_command[8192];

/* A disabled popup loses its arrow too. */
static void check_popup(frameDef_t *row, cstring_t name, bool enabled) {
    frameDef_t *popup = UI_FindChildFrame(row, name);
    frameDef_t *arrow = popup ? UI_FindChildFrame(popup, popup->Popup.ArrowFrame) : NULL;
    T_ASSERT(popup && !popup->disabled == enabled);
    T_ASSERT(arrow && !arrow->hidden == enabled);
}

TEST(menu_lobby_fixed_cpu, both_handicaps_lock_but_only_the_map_computer_locks_its_name) {
    menuImport_t saved = mi;
    frameDef_t *row;

    test_glue_setup();
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_lan_advanced 1");
    Cmd_ExecuteString("menu_advanced_observers 0");
    Cmd_ExecuteString("menu_game_setup_map \"Maps\\SlotList-fixedcpu.w3m\"");
    test_glue_tick(667);
    test_glue_tick(1000);
    check_popup(UI_FindFrame("CreateGamePlayerSlot0"), "RaceMenu", true);
    check_popup(UI_FindFrame("CreateGamePlayerSlot3"), "RaceMenu", false);
    row = UI_FindFrame("CreateGamePlayerSlot2");
    check_popup(row, "NameMenu", false);
    check_popup(row, "RaceMenu", true);
    check_popup(row, "HandicapMenu", false);
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_slot_type 2 0");
    Cmd_ExecuteString("menu_game_setup_slot_handicap 2 1");
    T_STREQ(captured_command, "");
    Cmd_ExecuteString("menu_game_setup_slot_race 2 2");
    T_NOT_NULL(strstr(captured_command, "lobby_slot 2 1 2 2 2 1 2 1 100 "));

    /* A computer added to a User slot still follows that player's race flags. */
    Cmd_ExecuteString("menu_game_setup_slot_type 1 3");
    row = UI_FindFrame("CreateGamePlayerSlot1");
    check_popup(row, "NameMenu", true);
    check_popup(row, "RaceMenu", false);
    check_popup(row, "HandicapMenu", false);
    Cmd_ExecuteString("menu_game_setup_slot_type 0 0");
    check_popup(UI_FindFrame("CreateGamePlayerSlot0"), "RaceMenu", false);
    Cmd_ExecuteString("menu_startserver");
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_advanced_observers 3");
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
