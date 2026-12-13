/* test_menu_lobby_after_game.c — the host's lobby after a game. The client suspends the menu at every map load
 * (CL_SuspendMenu: M_Shutdown clears every frame) and resumes it after (M_Init), which loads GameChatroom again, often
 * into the same frame: the setup screen kept its rows, cloned before the game and cleared with it, so the next lobby
 * came up with no slot rows, no map pane and "RacePopupMenuMenu has no row 0" (found loading a LAN save, #554). */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

#define MLAG_MAP "Maps\\SlotList-forces.w3m" // Defenders: two User slots; Spawns: two Computer slots

TEST(menu_lobby_after_game, the_hosts_next_lobby_has_its_rows) {
    test_glue_setup();
    FOR_LOOP(round, 2) { /* round 1 comes back from a game */
        frameDef_t *row, *race, *pane;
        M_Init();
        Cmd_ExecuteString("menu_host_lobby");
        test_glue_tick(667);
        test_glue_tick(1000);
        Cmd_ExecuteString("menu_game_setup_map \"" MLAG_MAP "\"");
        T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
        row = UI_FindFrame("CreateGamePlayerSlot0");
        race = row ? UI_FindChildFrame(row, "RacePopupMenuMenu") : NULL;
        T_NOT_NULL(row);
        T_ASSERT(row && !row->hidden);
        T_ASSERT(race && race->Menu.ItemCount > 0); /* Random and the four races */
        pane = UI_FindFrame("GameChatroom");
        pane = pane ? UI_FindChildFrame(pane, "MapInfoPaneContainer") : NULL;
        T_NOT_NULL(pane ? UI_FindChildFrame(pane, "MapNameValue") : NULL);
        Cmd_ExecuteString("menu_ingame");
        M_Shutdown(); /* the map loads */
    }
}
