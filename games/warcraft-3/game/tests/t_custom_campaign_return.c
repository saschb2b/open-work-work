#ifdef BZ_TESTS
/* A custom campaign's mission (a map stored in Campaigns\X.w3n, #575) ends where an official campaign's does, on its
 * campaign's missions: Quit Mission and the end of the game go to the menu route that reopens that campaign's mission
 * list (menu_main.c reads the campaign from the `map` cvar). docs/games/warcraft-3/file-docs/w3n.md. */
#include "shared/test.h"
#include "../g_local.h"

void setup_test_world(void);
bool G_ScoreTransitionPending(void);

static char ccr_action[32], ccr_arg[MAX_PATHLEN];

static void ccr_capture(sessionAction_t request, cstring_t arg) {
    strlcpy(ccr_action, request == SESSION_MENU ? "menu" : "other", sizeof(ccr_action));
    strlcpy(ccr_arg, arg ? arg : "", sizeof(ccr_arg));
}

static void ccr_run(void (*request)(void)) {
    void (*old_session)(sessionAction_t, cstring_t) = gi.RequestSession;
    uint32_t const clients = game.max_clients;
    PATHSTR old_map;

    strlcpy(old_map, level.map_path, sizeof(old_map));
    setup_test_world(); /* no human-controlled peers: single-player semantics */
    strlcpy(level.map_path, "Campaigns\\Duo.w3n\\One.w3m", sizeof(level.map_path));
    G_ResetScriptSave();
    ccr_action[0] = ccr_arg[0] = '\0';
    gi.RequestSession = ccr_capture;
    game.max_clients = 0; /* no score screen to present: the transition falls through to its destination */
    request();
    if (G_ScoreTransitionPending()) G_FlushScoreTransition();
    T_STREQ(ccr_action, "menu");
    T_STREQ(ccr_arg, "menu_single_player_custom_campaign_missions");
    strlcpy(level.map_path, old_map, sizeof(level.map_path));
    game.max_clients = clients;
    gi.RequestSession = old_session;
}

static void ccr_end_game(void) { G_RequestEndGame(false); }

TEST(wc3_custom_campaign_return, quit_mission_goes_to_the_campaigns_missions) { ccr_run(G_RequestQuitGame); }

TEST(wc3_custom_campaign_return, end_game_goes_to_the_campaigns_missions) { ccr_run(ccr_end_game); }
#endif
