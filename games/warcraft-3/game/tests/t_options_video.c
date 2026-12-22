#ifdef BZ_TESTS
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../hud/hud_menu_options.h"
#include "common/video_options.h"
void setup_test_world(void);

/* The shape of EscMenuOptionsPanel.fdf's options list, VideoPanel and the frames of GameplayPanel other pages copy (names
 * and anchor chains; the retail file is not in the fixture data): Video above Sound, Gamma with its notch, four labelled
 * popup rows chained down from Gamma, and a read-only text row. */
static char const opt_video_fdf[] =
    "Frame \"FRAME\" \"EscMenuOptionsPanel\" {\n"
    "  Width 0.5, Height 0.4,\n"
    "  Frame \"FRAME\" \"OptionsPanel\" {\n"
    "    Frame \"GLUETEXTBUTTON\" \"GameplayButton\" {\n"
    "      Width 0.2, Height 0.035, SetPoint TOP, \"EscMenuOptionsPanel\", TOP, 0.0, -0.067,\n"
    "    }\n"
    "    Frame \"GLUETEXTBUTTON\" \"VideoButton\" {\n"
    "      Width 0.2, Height 0.035, SetPoint TOP, \"GameplayButton\", BOTTOM, 0.0, -0.002,\n"
    "      ButtonText \"VideoButtonText\",\n"
    "      Frame \"TEXT\" \"VideoButtonText\" { Text \"Video\", }\n"
    "    }\n"
    "    Frame \"GLUETEXTBUTTON\" \"SoundButton\" {\n"
    "      Width 0.2, Height 0.035, SetPoint TOP, \"VideoButton\", BOTTOM, 0.0, -0.002,\n"
    "    }\n"
    "    Frame \"GLUETEXTBUTTON\" \"NetworkButton\" {\n"
    "      Width 0.2, Height 0.035, SetPoint TOP, \"SoundButton\", BOTTOM, 0.0, -0.002,\n"
    "    }\n"
    "  }\n"
    "  Frame \"FRAME\" \"GameplayPanel\" {\n"
    "    Frame \"TEXT\" \"GameplayTitleText\" { Text \"Gameplay Options\", SetPoint TOP, \"EscMenuOptionsPanel\", TOP, 0.0, -0.03, }\n"
    "    Frame \"TEXT\" \"GameSpeedLabel\" { Text \"Game Speed\", SetPoint TOPLEFT, \"EscMenuOptionsPanel\", TOPLEFT, 0.035, -0.05, }\n"
    "    Frame \"TEXT\" \"MouseScrollSlowLabel\" { Text \"Slow\", SetPoint TOPLEFT, \"GameSpeedLabel\", BOTTOMLEFT, 0.0, -0.05, }\n"
    "    Frame \"GLUECHECKBOX\" \"TooltipsCheckBox\" { Width 0.024, Height 0.024, SetPoint TOPLEFT, \"GameSpeedLabel\", BOTTOMLEFT, 0.0, -0.1, }\n"
    "    Frame \"TEXT\" \"TooltipsLabel\" { Text \"Enhanced Tooltips\", SetPoint LEFT, \"TooltipsCheckBox\", RIGHT, 0.003, 0.0, }\n"
    "    Frame \"GLUECHECKBOX\" \"SubgroupCheckBox\" { Width 0.024, Height 0.024, SetPoint TOPLEFT, \"TooltipsCheckBox\", BOTTOMLEFT, 0.0, 0.0, }\n"
    "    Frame \"TEXT\" \"CustomKeysLabel\" { SetPoint TOPLEFT, \"SubgroupCheckBox\", BOTTOMLEFT, 0.0, -0.01125, }\n"
    "    Frame \"TEXT\" \"DifficultyLabel\" { SetPoint TOPLEFT, \"CustomKeysLabel\", BOTTOMLEFT, 0.0, -0.01125, }\n"
    "  }\n"
    "  Frame \"FRAME\" \"VideoPanel\" {\n"
    "    Frame \"TEXT\" \"VideoTitleText\" { Text \"Video Options\", }\n"
    "    Frame \"TEXT\" \"GammaLabel\" { SetPoint TOPLEFT, \"EscMenuOptionsPanel\", TOPLEFT, 0.035, -0.05, }\n"
    "    Frame \"SLIDER\" \"GammaSlider\" { Width 0.125, SetPoint TOPLEFT, \"GammaLabel\", BOTTOMLEFT, 0.04, 0.0, }\n"
    "    Frame \"BACKDROP\" \"GammaNotch\" { Width 0.007, SetPoint BOTTOMLEFT, \"GammaSlider\", TOPLEFT, 0.025, 0.0, }\n"
    "    Frame \"TEXT\" \"ParticlesLabel\" { SetPoint TOPLEFT, \"GammaLabel\", BOTTOMLEFT, 0.0, -0.03, }\n"
    "    Frame \"TEXT\" \"LightsLabel\" { SetPoint TOPLEFT, \"ParticlesLabel\", BOTTOMLEFT, 0.0, -0.0176, }\n"
    "    Frame \"TEXT\" \"ShadowsLabel\" { SetPoint TOPLEFT, \"LightsLabel\", BOTTOMLEFT, 0.0, -0.0176, }\n"
    "    Frame \"TEXT\" \"OcclusionLabel\" { SetPoint TOPLEFT, \"ShadowsLabel\", BOTTOMLEFT, 0.0, -0.0176, }\n"
    "    Frame \"TEXT\" \"ResolutionLabel\" { SetPoint TOPLEFT, \"OcclusionLabel\", BOTTOMLEFT, 0.0, -0.03, }\n"
    "    Frame \"TEXT\" \"ResolutionValue\" { SetPoint TOPRIGHT, \"ResolutionLabel\", TOPLEFT, 0.216, 0.0, }\n"
    "    Frame \"POPUPMENU\" \"EscOptionsParticlesMenu\" {\n"
    "      Width 0.1375, Height 0.0245, SetPoint LEFT, \"ParticlesLabel\", RIGHT, 0.037, 0.0,\n"
    "      PopupMenuFrame \"EscOptionsParticlesPopupMenuMenu\",\n"
    "      Frame \"MENU\" \"EscOptionsParticlesPopupMenuMenu\" { MenuItemHeight 0.02, MenuItem \"LOW\", -2, }\n"
    "    }\n"
    "    Frame \"POPUPMENU\" \"EscOptionsLightsMenu\" {\n"
    "      Width 0.1375, Height 0.0245, SetPoint TOPLEFT, \"EscOptionsParticlesMenu\", BOTTOMLEFT, 0.0, -0.004,\n"
    "      PopupMenuFrame \"EscOptionsLightsPopupMenuMenu\",\n"
    "      Frame \"MENU\" \"EscOptionsLightsPopupMenuMenu\" { MenuItemHeight 0.02, MenuItem \"LOW\", -2, }\n"
    "    }\n"
    "    Frame \"POPUPMENU\" \"EscOptionsShadowsMenu\" {\n"
    "      Width 0.1375, Height 0.0245, SetPoint TOPLEFT, \"EscOptionsLightsMenu\", BOTTOMLEFT, 0.0, -0.004,\n"
    "      PopupMenuFrame \"EscOptionsShadowsPopupMenuMenu\",\n"
    "      Frame \"MENU\" \"EscOptionsShadowsPopupMenuMenu\" { MenuItemHeight 0.02, MenuItem \"OFF\", -2, }\n"
    "    }\n"
    "    Frame \"POPUPMENU\" \"EscOptionsOcclusionMenu\" {\n"
    "      Width 0.1375, Height 0.0245, SetPoint TOPLEFT, \"EscOptionsShadowsMenu\", BOTTOMLEFT, 0.0, -0.004,\n"
    "      PopupMenuFrame \"EscOptionsOcclusionPopupMenuMenu\",\n"
    "      Frame \"MENU\" \"EscOptionsOcclusionPopupMenuMenu\" { MenuItemHeight 0.02, MenuItem \"LOW\", -2, }\n"
    "    }\n"
    "  }\n"
    "}\n";

static uint32_t opt_frames_written, opt_unicasts;
static void opt_write(pfWriteType_t type, void const *value) { opt_frames_written += type == PF_UIWINDOWFRAME && value; }
static void opt_unicast(edict_t *ent) { (void)ent; opt_unicasts++; }

/* The popup under root whose action sets cvar (the action, then, is "local_cvar_popup <cvar> <values>"). */
static frameDef_t *opt_popup(frameDef_t const *root, cstring_t cvar) {
    frameDef_t const *tree[128];
    char prefix[64];
    uint32_t const count = UI_CollectFrameTree(root, tree, 128);
    snprintf(prefix, sizeof(prefix), UI_WINDOW_CVAR_POPUP_PREFIX "%s ", cvar);
    FOR_LOOP(i, count)
        if (tree[i]->Type == FT_POPUPMENU && !strncmp(tree[i]->OnClick, prefix, strlen(prefix))) return (frameDef_t *)tree[i];
    return NULL;
}

/* The shown frame of that name under root (the retail one may be hidden behind a copy). */
static frameDef_t *opt_shown(frameDef_t const *root, cstring_t name) {
    frameDef_t const *tree[128];
    uint32_t const count = UI_CollectFrameTree(root, tree, 128);
    FOR_LOOP(i, count) if (!strcmp(tree[i]->Name, name)) return (frameDef_t *)tree[i];
    return NULL;
}

/* A window carries only shown frames, in the order UI_CollectFrameTree gives, and an anchor resolves only to a frame
 * written before it (hud.c FindFrameNumber); any other falls back to the parent and the frame lands elsewhere. This and
 * opt_below are shared with t_options_multiplayer.c. */
bool opt_anchors_resolve(frameDef_t const *root) {
    frameDef_t const *tree[128];
    uint32_t const count = UI_CollectFrameTree(root, tree, 128);
    FOR_LOOP(i, count) {
        FOR_LOOP(p, FPP_COUNT) {
            frameDef_t const *to[2] = { tree[i]->Points.x[p].relativeTo, tree[i]->Points.y[p].relativeTo };
            FOR_LOOP(k, 2) {
                bool found = !to[k] || to[k] == tree[i]->Parent;
                FOR_LOOP(j, i) found = found || tree[j] == to[k];
                if (!found) {
                    fprintf(stderr, "t_options_video: %s anchors on %s, not written before it\n", tree[i]->Name, to[k]->Name);
                    return false;
                }
            }
        }
    }
    return true;
}

/* True when frame hangs from above: one of its vertical anchors is on it. */
bool opt_below(frameDef_t const *frame, frameDef_t const *above) {
    FOR_LOOP(i, FPP_COUNT) if (frame && frame->Points.y[i].used && frame->Points.y[i].relativeTo == above) return true;
    return false;
}

/* Loads the fixture into o (UI_ClearTemplates first; the caller clears again and restores hud.options): shared with the
 * tests of the rows on the copied pages (t_game_timer.c, t_player_color_palette.c, t_options_multiplayer.c). */
bool opt_video_load(EscMenuOptionsPanel_t *o) {
    static char fdf[sizeof(opt_video_fdf)];
    UI_ClearTemplates();
    memcpy(fdf, opt_video_fdf, sizeof(fdf)); /* the parser writes into its buffer */
    if (!UI_ParseFDF_Buffer("t_options_video.fdf", fdf)) return false;
    *o = (EscMenuOptionsPanel_t){
        .EscMenuOptionsPanel = UI_FindFrame("EscMenuOptionsPanel"), .OptionsPanel = UI_FindFrame("OptionsPanel"),
        .GameplayButton = UI_FindFrame("GameplayButton"),
        .VideoButton = UI_FindFrame("VideoButton"), .SoundButton = UI_FindFrame("SoundButton"),
        .NetworkButton = UI_FindFrame("NetworkButton"),
        .GameplayPanel = UI_FindFrame("GameplayPanel"), .GameplayTitleText = UI_FindFrame("GameplayTitleText"),
        .GameSpeedLabel = UI_FindFrame("GameSpeedLabel"), .MouseScrollSlowLabel = UI_FindFrame("MouseScrollSlowLabel"),
        .TooltipsCheckBox = UI_FindFrame("TooltipsCheckBox"), .TooltipsLabel = UI_FindFrame("TooltipsLabel"),
        .SubgroupCheckBox = UI_FindFrame("SubgroupCheckBox"),
        .CustomKeysLabel = UI_FindFrame("CustomKeysLabel"), .DifficultyLabel = UI_FindFrame("DifficultyLabel"),
        .VideoPanel = UI_FindFrame("VideoPanel"), .GammaSlider = UI_FindFrame("GammaSlider"),
        .GammaNotch = UI_FindFrame("GammaNotch"),
    };
    return o->VideoPanel && o->SoundButton;
}

/* Esc, Options: Video and Graphics offer the main menu's rows, each popup naming its cvar and every row's value for the
 * client and the Gamma slider its scale; the dead retail rows are gone. The Graphics page is a copy of VideoPanel behind
 * a tab between Video and Sound, with three more rows placed below the fourth, and its command shows it. */
TEST(wc3_options_video, ingame_video_and_graphics_rows_set_live_cvars) {
    EscMenuMainPanelGame_t old_menu = hud.menu;
    EscMenuOptionsPanel_t old_options = hud.options;
    bool old_connected = game.clients[0].connected;
    __typeof__(gi.Write) old_write = gi.Write;
    __typeof__(gi.unicast) old_unicast = gi.unicast;
    edict_t *player = &g_edicts[0];
    frameDef_t *video, *gfx, *tab, *row4, *occlusion, *sound, *iface, *itab;
    EscMenuOptionsPanel_t *o = &hud.options;

    setup_test_world();
    memset(&hud.menu, 0, sizeof(hud.menu));
    T_ASSERT(opt_video_load(o));
    video = o->VideoPanel, sound = o->SoundButton;

    UI_ConfigureGameMenuVideo(o);

    /* Video: Gamma's notch is r_gamma 1, a fifth of its travel here. FPS Display follows Upscaling. */
    T_STREQ(o->GammaSlider->OnClick, UI_WINDOW_CVAR_SLIDER_PREFIX "r_gamma 0:0.5 0.2:1 1:2.2");
    T_ASSERT(!o->GammaSlider->disabled);
    T_STREQ(UI_FindChildFrame(video, "EscOptionsParticlesMenu")->OnClick,
            UI_WINDOW_CVAR_POPUP_PREFIX "com_maxfps 30 60 64 120 144 165 240 0");
    T_STREQ(UI_FindChildFrame(video, "ParticlesLabel")->Text, "FPS Limit:");
    T_STREQ(UI_FindChildFrame(video, "EscOptionsLightsMenu")->OnClick, UI_WINDOW_CVAR_POPUP_PREFIX "r_vsync 0 1");
    T_STREQ(UI_FindChildFrame(video, "EscOptionsShadowsMenu")->OnClick,
            UI_WINDOW_CVAR_POPUP_PREFIX "r_render_scale 100 90 80 75 67 50");
    T_STREQ(UI_FindChildFrame(video, "EscOptionsOcclusionMenu")->OnClick, UI_WINDOW_CVAR_POPUP_PREFIX "r_upscale 0 1");
    frameDef_t *fps = opt_popup(video, "scr_showfps");
    T_NOT_NULL(fps);
    T_ASSERT(opt_below(fps, opt_popup(video, "r_upscale")));
    if (fps) {
        T_STREQ(fps->OnClick, UI_WINDOW_CVAR_POPUP_PREFIX "scr_showfps 0 1 2 3");
        T_EQ(UI_PopupMenuFrame(fps)->Menu.ItemCount, 4);
    }
    T_EQ(UI_PopupMenuFrame(UI_FindChildFrame(video, "EscOptionsParticlesMenu"))->Menu.ItemCount, 8);
    T_ASSERT(UI_FindChildFrame(video, "ResolutionLabel")->hidden && UI_FindChildFrame(video, "ResolutionValue")->hidden);

    /* Graphics: the image rows, Gamma's slider hidden, the fifth, sixth and seventh rows each below the one before. */
    gfx = UI_GameMenuCopiedPanel(o, "Graphics");
    T_NOT_NULL(gfx);
    T_ASSERT(gfx != video && gfx->Parent == video->Parent);
    T_NOT_NULL(opt_popup(gfx, "r_particles"));
    T_NOT_NULL(opt_popup(gfx, "r_unit_shadows"));
    T_NOT_NULL(opt_popup(gfx, "r_fxaa"));
    T_NOT_NULL(opt_popup(gfx, "r_anisotropy"));
    T_STREQ(opt_popup(gfx, "r_anisotropy")->OnClick, UI_WINDOW_CVAR_POPUP_PREFIX "r_anisotropy 1 2 4 8 16");
    T_STREQ(opt_popup(gfx, "r_sharpen")->OnClick, UI_WINDOW_CVAR_POPUP_PREFIX "r_sharpen 0 25 50 100");
    T_ASSERT(opt_popup(video, "r_sharpen") == NULL && opt_popup(gfx, "com_maxfps") == NULL);
    T_STREQ(opt_popup(gfx, "r_lighting")->OnClick, UI_WINDOW_CVAR_POPUP_PREFIX "r_lighting 0 1");
    T_STREQ(opt_popup(gfx, "r_water")->OnClick, UI_WINDOW_CVAR_POPUP_PREFIX "r_water 0 1");
    occlusion = UI_FindChildFrame(gfx, "EscOptionsOcclusionMenu");
    row4 = opt_popup(gfx, "r_fxaa");
    T_ASSERT(occlusion == opt_popup(gfx, "r_water") && row4 != occlusion);
    T_ASSERT(opt_below(row4, occlusion) && opt_below(opt_popup(gfx, "r_anisotropy"), row4));
    T_ASSERT(opt_below(opt_popup(gfx, "r_sharpen"), opt_popup(gfx, "r_anisotropy")));
    /* The first row keeps its FDF place below the (empty, shown) Gamma label, as on the Video page: in Gamma's own place
     * its popup touched the title. */
    T_ASSERT(opt_below(opt_shown(gfx, "ParticlesLabel"), opt_shown(gfx, "GammaLabel")));
    T_STREQ(opt_shown(gfx, "GammaLabel")->Text, "");
    T_STREQ(opt_shown(gfx, "ParticlesLabel")->Text, "Particles:");
    T_ASSERT(UI_FindChildFrame(gfx, "GammaSlider")->hidden && UI_FindChildFrame(gfx, "GammaNotch")->hidden);
    T_STREQ(UI_FindChildFrame(gfx, "VideoTitleText")->Text, "Graphics Options");

    /* Interface: the client's Gameplay popups (gameplay_rows), every row in its own place below the one before (#1214). */
    iface = UI_GameMenuCopiedPanel(o, "Interface");
    T_ASSERT(iface && iface != gfx && iface->Parent == video->Parent);
    if (iface) {
        frameDef_t *prev = NULL;
        FOR_LOOP(i, GAMEPLAY_ROW_COUNT) {
            frameDef_t *row = opt_popup(iface, gameplay_rows[i].cvar);
            T_ASSERT(row && !row->hidden && (!prev || opt_below(row, prev)));
            prev = row;
        }
        T_STREQ(UI_FindChildFrame(iface, "VideoTitleText")->Text, "Interface Options");
        T_ASSERT(opt_popup(gfx, "ui_hud_mode") == NULL && opt_popup(video, "ui_hud_mode") == NULL);
    }

    /* Each tab sits where Sound was, Graphics below Video, Interface below Graphics and Multiplayer below Interface, Sound
     * and Network one step lower: copies made after the tab, the earlier ones hidden, so that on every page each shown
     * frame hangs from one the window writes before it. */
    tab = UI_FindChildFrame(o->OptionsPanel, "GraphicsButton");
    itab = UI_FindChildFrame(o->OptionsPanel, "InterfaceButton");
    T_NOT_NULL(tab);
    T_NOT_NULL(itab);
    T_STREQ(tab->OnClick, MENU_OPTIONS_PAGE_COMMAND "graphics");
    T_STREQ(itab->OnClick, MENU_OPTIONS_PAGE_COMMAND "interface");
    T_ASSERT(opt_below(tab, o->VideoButton) && opt_below(itab, tab));
    T_ASSERT(opt_below(o->SoundButton, UI_FindChildFrame(o->OptionsPanel, "MultiplayerButton")) && opt_below(o->NetworkButton, o->SoundButton));
    T_STREQ(tab->Control.TabFocusNext, "InterfaceButton");
    T_STREQ(itab->Control.TabFocusNext, "MultiplayerButton");
    T_ASSERT(o->SoundButton != sound && sound->hidden && !o->SoundButton->hidden);
    UI_SetGameMenuOptionsPage(o, MENU_OPTIONS_CATEGORIES);
    T_ASSERT(opt_anchors_resolve(o->EscMenuOptionsPanel));
    UI_SetGameMenuOptionsPage(o, MENU_OPTIONS_VIDEO);
    T_ASSERT(opt_anchors_resolve(o->EscMenuOptionsPanel));
    UI_SetGameMenuOptionsPage(o, MENU_OPTIONS_GRAPHICS);
    T_ASSERT(opt_anchors_resolve(o->EscMenuOptionsPanel));
    UI_SetGameMenuOptionsPage(o, MENU_OPTIONS_INTERFACE);
    T_ASSERT(opt_anchors_resolve(o->EscMenuOptionsPanel) && !iface->hidden && gfx->hidden && video->hidden);

    /* Its command writes the Options window with Graphics up and Video down, and back. */
    hud.menu.EscMenuMainPanel = UI_Spawn(FT_FRAME, NULL);
    hud.menu.EscMenuBackdrop = UI_Spawn(FT_FRAME, hud.menu.EscMenuMainPanel);
    player->client = &game.clients[0];
    player->client->connected = true;
    gi.Write = opt_write, gi.unicast = opt_unicast, opt_frames_written = opt_unicasts = 0;
    G_ClientCommand(player, 1, (cstring_t[]){ "wc3_menu_options_graphics" });
    T_ASSERT(!gfx->hidden && video->hidden && o->OptionsPanel->hidden);
    T_ASSERT(opt_frames_written > 0);
    T_EQ(opt_unicasts, 1);
    G_ClientCommand(player, 1, (cstring_t[]){ "wc3_menu_options_interface" });
    T_ASSERT(!iface->hidden && gfx->hidden && video->hidden);
    G_ClientCommand(player, 1, (cstring_t[]){ "wc3_menu_options_video" });
    T_ASSERT(gfx->hidden && iface->hidden && !video->hidden);

    gi.Write = old_write, gi.unicast = old_unicast;
    UI_ClearTemplates();
    hud.menu = old_menu, hud.options = old_options;
    game.clients[0].connected = old_connected;
}
#endif
