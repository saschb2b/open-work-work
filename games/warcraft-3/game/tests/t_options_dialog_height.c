#ifdef BZ_TESTS
/* Esc, Options: every page of the in-game dialog fits a 0.6-tall screen (issue #1214). The Gameplay page grew 0.048
 * per client popup row below Difficulty, and with six rows (HUD Layout to Quick Cast) the dialog ran past the top of a
 * 1280x720 screen; the rows are the Interface page's now, so no page's height follows GAMEPLAY_ROW_COUNT. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
#include "common/video_options.h"
void setup_test_world(void);
bool opt_gameplay_load(EscMenuOptionsPanel_t *o); /* t_options_gameplay.c */

#define ODH_SCREEN 0.6f // FDF units; the height of the 4:3 frame the dialog is laid out in

static void odh_write(pfWriteType_t type, void const *value) { (void)type, (void)value; }
static void odh_unicast(edict_t *ent) { (void)ent; }

TEST(wc3_options_dialog_height, gameplay_page_fits_the_screen) {
    EscMenuMainPanelGame_t old_menu = hud.menu;
    EscMenuOptionsPanel_t old_options = hud.options, *o = &hud.options;
    bool old_connected = game.clients[0].connected;
    __typeof__(gi.Write) old_write = gi.Write;
    __typeof__(gi.unicast) old_unicast = gi.unicast;
    edict_t *player = &g_edicts[0];

    setup_test_world();
    memset(&hud.menu, 0, sizeof(hud.menu));
    T_ASSERT(opt_gameplay_load(o));
    UI_ConfigureGameMenuGameplay(o);
    hud.menu.EscMenuMainPanel = UI_Spawn(FT_FRAME, NULL);
    hud.menu.EscMenuBackdrop = UI_Spawn(FT_FRAME, hud.menu.EscMenuMainPanel);
    player->client = &game.clients[0];
    player->client->connected = true;
    gi.Write = odh_write, gi.unicast = odh_unicast;
    G_ClientCommand(player, 1, (cstring_t[]){ "wc3_menu_options_gameplay" });
    T_ASSERT(!o->GameplayPanel->hidden);
    T_ASSERT(hud.menu.EscMenuMainPanel->Height > 0 && hud.menu.EscMenuMainPanel->Height < ODH_SCREEN);
    T_FEQ(hud.menu.EscMenuBackdrop->Height, hud.menu.EscMenuMainPanel->Height, 0.0001f);

    gi.Write = old_write, gi.unicast = old_unicast;
    UI_ClearTemplates();
    hud.menu = old_menu, hud.options = old_options;
    game.clients[0].connected = old_connected;
}
#endif
