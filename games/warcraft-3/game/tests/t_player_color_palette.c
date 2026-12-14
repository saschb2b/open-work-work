#ifdef BZ_TESTS
/* A player's colour is the viewer's own choice (r_player_colors, Classic or Reforged; issue #490): the game sends a
 * name drawn in a player's colour as that colour's ID with UIFLAG_TEAM_COLOR, and each client's renderer gives the
 * RGB of the palette its player picked. The game used to bake its own build's palette into the frame, so every
 * player of a LAN game saw the host's. */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
#include "common/video_options.h"

void setup_test_world(void);
bool opt_video_load(EscMenuOptionsPanel_t *o); /* t_options_video.c */

static uiFrame_t pcp_name;
static bool pcp_seen;

static void pcp_write(pfWriteType_t type, void const *data) {
    uiFrame_t const *frame = data;
    if (type != PF_UIFRAME || !frame || frame->flags.type != FT_STRING || !frame->text) return;
    if (!strcmp(frame->text, "PaletteOwner")) pcp_name = *frame, pcp_seen = true;
}

static void pcp_unicast(edict_t *ent) { (void)ent; }

/* Team Resources (the engine's own multiboard for advanced shared control) names each owner in their colour. */
TEST(wc3_player_color_palette, team_resources_sends_the_owners_colour_id) {
    edict_t *viewer = &g_edicts[0];
    gameClient_t *owner = &game.clients[1];
    void (*old_write)(pfWriteType_t, void const *) = gi.Write;
    void (*old_unicast)(edict_t *) = gi.unicast;
    string_t old_name;
    uint32_t old_color;
    char name[] = "PaletteOwner";

    setup_test_world();
    G_SetClientConnected(viewer, true);
    UI_LoadHudCorner();
    UI_LoadHudMultiboard();
    old_name = owner->ps.name, old_color = owner->ps.color;
    owner->ps.name = name;
    owner->ps.color = 13; /* navy, not the owner's number: the ID sent is the colour, not the slot */
    G_SetPlayerAlliance(&viewer->client->ps, &owner->ps, ALLIANCE_PASSIVE, true);
    G_SetPlayerAlliance(&owner->ps, &viewer->client->ps, ALLIANCE_SHARED_CONTROL, true);
    G_SetPlayerAlliance(&owner->ps, &viewer->client->ps, ALLIANCE_SHARED_ADVANCED_CONTROL, true);
    pcp_seen = false;
    gi.Write = pcp_write, gi.unicast = pcp_unicast;
    UI_WriteMultiboard(viewer);
    gi.Write = old_write, gi.unicast = old_unicast;
    owner->ps.name = old_name, owner->ps.color = old_color;

    T_ASSERT(pcp_seen);
    T_ASSERT(pcp_name.flagsvalue & UIFLAG_TEAM_COLOR);
    T_EQ(pcp_name.color.r, 13);
    T_EQ(pcp_name.color.g, 0);
    T_EQ(pcp_name.color.b, 0);
    T_EQ(pcp_name.color.a, 255);
}

/* Esc, Options, Interface: Player Colors is a popup row below HUD Layout setting r_player_colors on the client,
 * Classic 0 or Reforged 1, as the main menu's Interface page does (issue #1214 moved both off the Gameplay page). */
TEST(wc3_player_color_palette, ingame_interface_page_offers_player_colors) {
    EscMenuOptionsPanel_t old_options = hud.options, *o = &hud.options;
    frameDef_t *panel, *hud_popup, *popup, *menu;

    setup_test_world();
    T_ASSERT(opt_video_load(o));
    UI_ConfigureGameMenuVideo(o);
    panel = UI_GameMenuCopiedPanel(o, "Interface");
    hud_popup = panel ? UI_FindChildFrame(panel, "EscOptionsParticlesMenu") : NULL;
    popup = panel ? UI_FindChildFrame(panel, "EscOptionsLightsMenu") : NULL;
    menu = popup ? UI_PopupMenuFrame(popup) : NULL;
    T_NOT_NULL(hud_popup);
    T_NOT_NULL(menu);
    if (hud_popup && menu) {
        T_STREQ(hud_popup->OnClick, UI_WINDOW_CVAR_POPUP_PREFIX "ui_hud_mode 0 1");
        T_STREQ(UI_FindChildFrame(panel, "LightsLabel")->Text, "Player Colors:");
        T_STREQ(popup->OnClick, UI_WINDOW_CVAR_POPUP_PREFIX "r_player_colors 0 1");
        T_EQ(menu->Menu.ItemCount, 2);
        T_STREQ(menu->Menu.Items[0].text, "Classic");
        T_STREQ(menu->Menu.Items[1].text, "Reforged");
    }
    UI_ClearTemplates();
    hud.options = old_options;
}

#endif
