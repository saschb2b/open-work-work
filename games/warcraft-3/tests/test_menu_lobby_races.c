/* WarChasers (#1019) gives players race picks in config() despite clear race bits in its version 18 W3I. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
extern char captured_command[8192];

TEST(menu_lobby_races, config_overrides_fixed_settings_for_players_and_computers) {
    menuImport_t saved = mi;
    test_glue_setup();
    Cmd_ExecuteString("menu_host_lobby");
    test_glue_tick(667);
    test_glue_tick(1000);
    /* Same W3I as FixedSettings.w3m (only player 0 selectable). The script reverses both choices. */
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_map \"TestUI\\RaceConfig.w3m\"");
    T_NOT_NULL(strstr(captured_command, "lobby_picks 1 0x2a 0x2b\n"));
    frameDef_t *race = UI_FindChildFrame(UI_FindFrame("CreateGamePlayerSlot1"), "RaceMenu");
    frameDef_t *arrow = race ? UI_FindChildFrame(race, race->Popup.ArrowFrame) : NULL;
    T_ASSERT(race && race->disabled && arrow && arrow->hidden); /* Open, reserved for the joining player */
    Cmd_ExecuteString("menu_game_setup_slot_type 1 3");
    T_ASSERT(race && !race->disabled && arrow && !arrow->hidden);
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_slot_race 0 1");
    T_STREQ(captured_command, "");
    Cmd_ExecuteString("menu_game_setup_slot_race 1 1");
    T_NOT_NULL(strstr(captured_command, "lobby_slot 1 1 1 2 1 "));
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_map \"Maps\\FixedSettings.w3m\"");
    T_NOT_NULL(strstr(captured_command, "lobby_picks 1 0x2b 0x2a\n"));
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
