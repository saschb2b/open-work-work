#ifdef BZ_TESTS
/*
 * t_game_speed_menu.c — the Esc menu's Game Speed slider changes the game's speed (issue #705).
 *
 * Measured 2026-12-13 in 1.29.2 (tools/oww.py retail, a probe map counting game seconds on screen,
 * docs/gameplay-and-sound-options.md#game-speed): in a single-player game the slider read "Fast" and the game ran 10
 * game seconds in 10.2 real ones; dragged to "Slow" and closed, 6 in 10.3, and the page opened again read "Slow".
 * With MAP_LOCK_SPEED set the slider still moved to "Slow" but the game kept 10 in 10.3, and the page opened again
 * read "Fast". Here the slider was disabled.
 */
#include "test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
void setup_test_world(void);

#define GSM_PLAYERS 2 // player slots; the host and, in a LAN game, a second human

static char const gsm_fdf[] =
    "Frame \"FRAME\" \"EscMenuBackdrop\" { Width 0.5, Height 0.4, }\n"
    "Frame \"FRAME\" \"EscMenuMainPanel\" {\n"
    "  Width 0.5, Height 0.4,\n"
    "  Frame \"FRAME\" \"EscMenuOptionsPanel\" {\n"
    "    Width 0.5, Height 0.4,\n"
    "    Frame \"FRAME\" \"GameplayPanel\" {\n"
    "      Frame \"TEXT\" \"GameSpeedLabel\" { SetPoint TOPLEFT, \"EscMenuOptionsPanel\", TOPLEFT, 0.035, -0.05, }\n"
    "      Frame \"SLIDER\" \"GameSpeedSlider\" {\n"
    "        Width 0.209, SetPoint TOPLEFT, \"GameSpeedLabel\", BOTTOMLEFT, 0.00375, -0.0025,\n"
    "        SliderMinValue 0, SliderMaxValue 2, SliderInitialValue 1, SliderStepSize 1,\n"
    "      }\n"
    "      Frame \"TEXT\" \"GameSpeedValue\" { SetPoint BOTTOMRIGHT, \"GameSpeedSlider\", TOPRIGHT, 0.0, 0.0025, }\n"
    "    }\n"
    "  }\n"
    "}\n";

static mapInfo_t const *gsm_saved_mapinfo;
static mapInfo_t gsm_info;
static EscMenuOptionsPanel_t gsm_saved_options;
static frameDef_t *gsm_saved_main, *gsm_saved_backdrop;
static uint32_t gsm_state, gsm_windows;
static __typeof__(gi.Write) gsm_old_write;
static __typeof__(gi.unicast) gsm_old_unicast;

/* Counts svc_window opens: byte svc_window, then byte UI_WINDOW_OPEN. */
static void gsm_write(pfWriteType_t type, void const *data) {
    int32_t const value = type == PF_BYTE ? *(uint8_t const *)data : -1;
    if (gsm_state == 1 && value == UI_WINDOW_OPEN) gsm_windows++;
    gsm_state = value == svc_window;
}
static void gsm_unicast(edict_t *ent) { (void)ent; }

/* The host's Gameplay page at `speed`, in a single-player game or with `lan` a second human's. */
static edict_t *gsm_begin(bool lan, uint32_t speed) {
    char fdf[sizeof(gsm_fdf)];
    edict_t *host = &g_edicts[0];
    setup_test_world();
    UI_ClearTemplates();
    UI_EnsureFDF("UI\\FrameDef\\GlobalStrings.fdf");
    memcpy(fdf, gsm_fdf, sizeof(fdf)); /* the parser writes into its buffer */
    T_ASSERT(UI_ParseFDF_Buffer("t_game_speed_menu.fdf", fdf));
    gsm_saved_options = hud.options, gsm_saved_main = hud.menu.EscMenuMainPanel;
    gsm_saved_backdrop = hud.menu.EscMenuBackdrop;
    hud.options = (EscMenuOptionsPanel_t){
        .EscMenuOptionsPanel = UI_FindFrame("EscMenuOptionsPanel"), .GameplayPanel = UI_FindFrame("GameplayPanel"),
        .GameSpeedSlider = UI_FindFrame("GameSpeedSlider"), .GameSpeedValue = UI_FindFrame("GameSpeedValue"),
    };
    hud.menu.EscMenuMainPanel = UI_FindFrame("EscMenuMainPanel");
    hud.menu.EscMenuBackdrop = UI_FindFrame("EscMenuBackdrop");
    gsm_saved_mapinfo = level.mapinfo;
    memset(&gsm_info, 0, sizeof(gsm_info));
    FOR_LOOP(i, GSM_PLAYERS) {
        gsm_info.players[i].used = true;
        gsm_info.players[i].playerType = i == 0 || lan ? kPlayerTypeHuman : kPlayerTypeComputer;
        game.clients[i].ps.number = i, game.clients[i].connected = i == 0 || lan;
    }
    level.mapinfo = &gsm_info;
    level.setup.map_flags &= ~WC3_MAP_LOCK_SPEED;
    G_SetGameSpeed(speed, false);
    host->client = game.clients;
    gsm_old_write = gi.Write, gsm_old_unicast = gi.unicast;
    gi.Write = gsm_write, gi.unicast = gsm_unicast;
    gsm_state = gsm_windows = 0;
    return host;
}

static void gsm_end(void) {
    gi.Write = gsm_old_write, gi.unicast = gsm_old_unicast;
    level.mapinfo = gsm_saved_mapinfo;
    level.setup.map_flags &= ~WC3_MAP_LOCK_SPEED;
    G_SetGameSpeed(2, false);
    hud.options = gsm_saved_options, hud.menu.EscMenuMainPanel = gsm_saved_main;
    hud.menu.EscMenuBackdrop = gsm_saved_backdrop;
    FOR_LOOP(i, GSM_PLAYERS) game.clients[i].connected = false;
    UI_ClearTemplates();
}

static void gsm_command(edict_t *ent, cstring_t speed) {
    G_ClientCommand(ent, 2, (cstring_t[]){ "wc3_game_speed", speed });
}

/* Single player: the page shows Fast at the slider's right end and the slider sends its stop; Slow then slows the
 * game and the page is written again, reading Slow. */
TEST(wc3_game_speed_menu, single_player_slider_changes_the_game_speed) {
    edict_t *host = gsm_begin(false, 2);
    frameDef_t *slider = hud.options.GameSpeedSlider;
    T_ASSERT(strcmp(UI_GetString("SLOW"), UI_GetString("FAST")));
    UI_ShowGameMenuOptionsGameplay(host);
    T_EQ(gsm_windows, 1);
    T_STREQ(slider->OnClick, UI_WINDOW_COMMAND_SLIDER_PREFIX "wc3_game_speed 0:0 0.5:1 1:2");
    T_ASSERT(!slider->disabled);
    T_FEQ(slider->Slider.InitialValue, 2.0f, 0.0001f);
    T_STREQ(hud.options.GameSpeedValue->Text, UI_GetString("FAST"));

    gsm_command(host, "0");
    T_EQ(level.setup.speed, 0);
    T_EQ(gsm_windows, 2);
    T_FEQ(slider->Slider.InitialValue, 0.0f, 0.0001f);
    T_STREQ(hud.options.GameSpeedValue->Text, UI_GetString("SLOW"));
    gsm_command(host, "0"); /* no change: nothing to write again */
    T_EQ(gsm_windows, 2);
    gsm_end();
}

/* MAP_LOCK_SPEED: the slider still moves, as in 1.29.2, but the game keeps its speed and the page is not written
 * again, so the slider rests where the player left it until the page opens anew. */
TEST(wc3_game_speed_menu, locked_speed_refuses_the_slider) {
    edict_t *host = gsm_begin(false, 2);
    level.setup.map_flags |= WC3_MAP_LOCK_SPEED;
    UI_ShowGameMenuOptionsGameplay(host);
    T_ASSERT(!hud.options.GameSpeedSlider->disabled);
    gsm_command(host, "0");
    T_EQ(level.setup.speed, 2);
    T_EQ(gsm_windows, 1);
    gsm_end();
}

/* A LAN game: the slider is disabled and sends nothing, and the command changes nothing. */
TEST(wc3_game_speed_menu, lan_game_keeps_its_speed) {
    edict_t *host = gsm_begin(true, 1);
    UI_ShowGameMenuOptionsGameplay(host);
    T_ASSERT(hud.options.GameSpeedSlider->disabled);
    T_STREQ(hud.options.GameSpeedSlider->OnClick, "");
    T_STREQ(hud.options.GameSpeedValue->Text, UI_GetString("NORMAL"));
    gsm_command(host, "2");
    T_EQ(level.setup.speed, 1);
    gsm_end();
}
#endif
