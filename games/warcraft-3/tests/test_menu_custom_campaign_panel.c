/* #977. Capture the settled panels behind the list and the campaign details. */
#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "common/common.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);

static unsigned panels;

static int empty_list(cstring_t path, cstring_t ext, string_t out, int size) { return 0; }

/* TopLeftPanel draws first. Only the Create pose lowers the list pane without a second panel. */
static void check_panel(drawSprite_t const *sprite) {
    if (panels == 0) T_STREQ(sprite->anim, "BattlenetCustomCreate Stand");
    if (panels == 1) T_STREQ(sprite->anim, "BattlenetCustom Stand");
    panels++;
}

TEST(menu_custom_campaign_panel, one_pane_behind_the_list) {
    menuImport_t saved = mi;
    test_glue_setup();
    refExport_t *renderer = mi.GetRenderer();
    void (*draw)(drawSprite_t const *) = renderer->DrawSprite;
    mi.FS_GetFileList = empty_list;
    Cmd_ExecuteString("menu_single_player_custom_campaign");
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &customCampaignScreen);
    panels = 0;
    renderer->DrawSprite = check_panel;
    test_glue_tick(1);
    renderer->DrawSprite = draw;
    T_ASSERT(panels >= 2);
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
