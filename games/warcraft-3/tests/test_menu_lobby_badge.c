/* WarChasers in 1.29.2 shows four User slots on the badge even with Dungeon Denizens in the lobby (#1024). */
#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

TEST(menu_lobby_badge, counts_user_slots_even_when_computers_play) {
    frameDef_t *pane, *badge, *cpu, *name;

    test_glue_setup();
    Cmd_ExecuteString("menu_host_lobby");
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_game_setup_map \"Maps\\SlotList-forces.w3m\""); /* two Users and two Computers */
    pane = UI_FindChildFrame(UI_FindFrame("GameChatroom"), "MapInfoPaneContainer");
    badge = UI_FindChildFrame(pane, "MaxPlayersValue");
    cpu = UI_FindFrame("CreateGamePlayerSlot3");
    T_ASSERT(cpu && !cpu->hidden);
    T_STREQ(badge ? badge->Text : "", "2");

    Cmd_ExecuteString("menu_game_setup_map \"Maps\\SlotList-plain.w3m\""); /* two Users */
    Cmd_ExecuteString("menu_game_setup_slot_type 1 3"); /* the host fills a User slot with a computer */
    name = UI_FindChildFrame(UI_FindFrame("CreateGamePlayerSlot1"), "NameMenu");
    T_STREQ(UI_PopupTitleTextFrame(name)->Text, "Fixture Computer (Normal)");
    T_STREQ(badge ? badge->Text : "", "2");
    Cmd_ExecuteString("menu_ingame");
}
