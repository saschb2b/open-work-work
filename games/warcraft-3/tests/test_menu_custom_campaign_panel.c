/* test_menu_custom_campaign_panel.c — the Custom Campaigns screen stands on one tall left panel, as 1.29.2's does
 * (#977): TopLeftPanel.mdx's BattlenetCustomCreate pose, Create Game's, whose panel holds the campaign list and the
 * difficulty. SinglePlayerSkirmish's pose, the Custom Game screen's, splits the panel and drew a border across the list. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
cstring_t test_glue_sprite_anim(uint32_t side);

/* No campaigns: the panel is the screen's whatever it lists. */
static int mcp_list(cstring_t path, cstring_t ext, string_t out, int size) { (void)path, (void)ext, (void)out, (void)size; return 0; }

TEST(menu_custom_campaign_panel, the_left_panel_stands_whole_as_on_create_game) {
    menuImport_t saved = mi;

    test_glue_setup();
    mi.FS_GetFileList = mcp_list;
    Cmd_ExecuteString("menu_single_player_custom_campaign");
    test_glue_tick(1000);
    test_glue_tick(1000);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &customCampaignScreen);
    T_STREQ(test_glue_sprite_anim(0), "BattlenetCustomCreate Stand");
    /* Back leaves for the single-player screen's own pose. */
    Cmd_ExecuteString("menu_game");
    test_glue_tick(1000);
    test_glue_tick(1000);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &singlePlayerMenuScreen);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
