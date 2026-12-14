/* test_menu_campaign_host.c — hosting a campaign mission on LAN from the campaign screen (#1320,
 * docs/games/warcraft-3/coop-campaign.md). The mission screen's play pop-up (a clone of the Difficulty pop-up) reads
 * Single Player or Local Area Network, GlobalStrings' main-menu words without their hotkey colour. With Local Area
 * Network a mission's button opens the host's LAN lobby on that mission, whose options carry WC3_MAP_CAMPAIGN_SESSION
 * so the game plays it as the host's campaign (t_campaign_lan_session.c is the game's side). Single Player still
 * starts the mission alone, and a map from the lobby's own list is no campaign mission. */
#include <string.h>

#include "test.h"
#include "../menu/menu_local.h"
#include "../menu/menu_screen.h"
#include "../common/game_options.h"

void test_glue_setup(void);
void test_glue_tick(uint32_t msec);
extern char captured_command[8192];

/* The mission list's item for Human01. An FFMPEG build lists the fixture's IntroCinematic and OpenCinematic first
 * (as test_menu_fdf.c's Tutorial rows show); item 0 there plays a movie through mi.PlayMovie, which this test leaves
 * NULL, so selecting 0 crashed CI's FFMPEG=1 run. */
#ifdef BZ_FFMPEG
#define MCH_HUMAN01 "2" // list item; Intro and Opening cinematics come first in FFMPEG builds
#else
#define MCH_HUMAN01 "0" // list item; without FFMPEG the cinematics are not listed
#endif

/* The options word of the last `lobby_options` line, or 0 when there is none. */
static unsigned mch_options(void) {
    unsigned options = 0;
    cstring_t line = NULL;
    for (cstring_t p = captured_command; (p = strstr(p, "lobby_options ")); p++) line = p;
    return line && sscanf(line, "lobby_options 0x%x", &options) == 1 ? options : 0;
}

static frameDef_t *mch_title(void) {
    frameDef_t *play = UI_FindFrame("MissionPlaySelect");
    return play ? UI_FindChildFrame(play, "CampaignPopupMenuTitleTextTemplate") : NULL;
}

static void mch_campaign(void) {
    Cmd_ExecuteString("menu_game");
    test_glue_tick(667);
    test_glue_tick(1000);
    Cmd_ExecuteString("menu_single_player_campaign");
    test_glue_tick(667);
    Cmd_ExecuteString("menu_single_player_campaign_human");
}

TEST(menu_campaign_host, local_area_network_hosts_the_mission_as_the_campaign) {
    menuImport_t saved = mi;
    frameDef_t *title;

    test_glue_setup();
    mch_campaign();
    T_ASSERT(UI_FindFrame("MissionPlaySelect") && !UI_FindFrame("MissionPlaySelect")->hidden);
    T_ASSERT((title = mch_title()) && !strcmp(title->Text, "Fixture Single Player"));

    /* Single Player: the mission starts alone, as before. */
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_single_player_mission_select " MCH_HUMAN01);
    T_NOT_NULL(strstr(captured_command, "map \"Maps\\Campaign\\Human01.w3m\""));
    T_NULL(strstr(captured_command, "lobby_prepare"));

    /* Local Area Network: the host's lobby on the mission, with the campaign session in its options. */
    Cmd_ExecuteString("menu_single_player_play 1");
    T_ASSERT((title = mch_title()) && !strcmp(title->Text, "Fixture Local Area Network"));
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_single_player_mission_select " MCH_HUMAN01);
    test_glue_tick(667);
    test_glue_tick(1000);
    T_ASSERT(UI_GetCurrentScreen() == &gameSetupScreen);
    T_NOT_NULL(strstr(captured_command, "lobby_prepare \"Maps\\\\Campaign\\\\Human01.w3m\""));
    T_ASSERT(mch_options() & WC3_MAP_CAMPAIGN_SESSION);
    T_NULL(strstr(captured_command, "map \"Maps\\Campaign\\Human01.w3m\""));

    /* Another map in that lobby, or LAN Create's own list, is a plain multiplayer game. */
    captured_command[0] = '\0';
    Cmd_ExecuteString("menu_game_setup_map \"Maps\\SlotList-solo.w3m\"");
    T_NOT_NULL(strstr(captured_command, "lobby_options "));
    T_ASSERT(!(mch_options() & WC3_MAP_CAMPAIGN_SESSION));

    /* The pick lasts: the campaign screen still reads Local Area Network when the host comes back. */
    mch_campaign();
    T_ASSERT((title = mch_title()) && !strcmp(title->Text, "Fixture Local Area Network"));
    Cmd_ExecuteString("menu_single_player_play 0");
    Cmd_ExecuteString("menu_ingame");
    mi = saved;
}
