#ifdef BZ_TESTS
/*
 * t_lan_pause.c — Pause Game in a LAN game (issue #554), as 1.29.2 measured it (docs/games/warcraft-3/
 * pause-and-modal-ui.md#multiplayer-pause): three pauses a player, any player resumes, an observer does neither, a
 * referee pauses without a count and only a referee resumes that; while paused every world dims, no selection takes
 * and chat still works, and the open game menus turn Pause Game into Resume Game. The whole path between two game
 * processes is `tools/lan_pair.py --guest native --pause`.
 */
#include "test.h"
#include "t_utils.h"
#include "../g_local.h"
#include "../hud/chat_lines.h"
#include "common/game_options.h"

void setup_test_world(void);
edict_t *alloc_test_unit(uint32_t class_id, float x, float y);

#define LP_PLAYERS 3 // players; host 0 and guest 1 play, player 2 watches
#define LP_WATCHER 2 // player number; an observer, a referee when the lobby set Referees
#define LP_HOST "|cffff0303Host|r" // Host in player 0's colour, the default palette's red
#define LP_GUEST "|cff0042ffGuest|r" // Guest in player 1's colour, the default palette's blue

static mapInfo_t const *lp_saved_mapinfo;
static mapInfo_t lp_info;
static char lp_names[LP_PLAYERS][16] = { "Host", "Guest", "Obs" };
static bool lp_paused;
static uint32_t lp_state, lp_refreshes, lp_opens;
static __typeof__(gi.SetPaused) lp_old_paused;

static void lp_set_paused(bool paused) { lp_paused = paused; }

/* Counts svc_window opens (byte svc_window, byte UI_WINDOW_OPEN, long id, long class, long flags) and refreshes. */
static void lp_write(pfWriteType_t type, void const *data) {
    int32_t const value = type == PF_BYTE || type == PF_LONG ? *(int32_t const *)data : -1;
    if (lp_state == 0) lp_state = type == PF_BYTE && value == svc_window;
    else if (lp_state == 1) lp_state = type == PF_BYTE && value == UI_WINDOW_OPEN ? 2 : 0;
    else if (lp_state < 4) lp_state++;
    else lp_opens++, lp_refreshes += ((uint32_t)value & UI_WINDOW_REFRESH) ? 1 : 0, lp_state = 0;
}
static void lp_unicast(edict_t *ent) { (void)ent; }

/* Two humans playing and a third player watching, as a LAN lobby with Observers seats them. */
static void lp_seat(uint32_t map_flags) {
    setup_test_world();
    lp_saved_mapinfo = level.mapinfo;
    memset(&lp_info, 0, sizeof(lp_info));
    memset(&level.pause, 0, sizeof(level.pause));
    FOR_LOOP(i, LP_PLAYERS) {
        gameClient_t *client = game.clients + i;
        mapPlayer_t *slot = lp_info.players + i;
        slot->used = i != LP_WATCHER;
        slot->playerType = i == LP_WATCHER ? kPlayerTypeNone : kPlayerTypeHuman;
        slot->lobbyObserver = i == LP_WATCHER;
        memset(&client->message, 0, sizeof(client->message));
        client->mapplayer = lp_info.players + i;
        client->ps.number = i, client->ps.color = i, client->ps.name = lp_names[i], client->ps.cinefade = 0;
        client->connected = true;
        client->ps.stats[PLAYERSTATE_OBSERVER] = i == LP_WATCHER;
    }
    level.mapinfo = &lp_info;
    level.setup.map_flags = map_flags;
    lp_old_paused = gi.SetPaused;
    gi.SetPaused = lp_set_paused;
    lp_paused = false;
}

static void lp_end(void) {
    level.mapinfo = lp_saved_mapinfo;
    level.setup.map_flags = 0;
    memset(&level.pause, 0, sizeof(level.pause));
    gi.SetPaused = lp_old_paused;
    FOR_LOOP(i, LP_PLAYERS) {
        gameClient_t *client = game.clients + i;
        client->ps.stats[PLAYERSTATE_OBSERVER] = 0, client->mapplayer = NULL, client->ps.cinefade = 0;
    }
}

static void lp_command(uint32_t player, cstring_t command) {
    G_ClientCommand(G_GetPlayerEntityByNumber(player), 1, (cstring_t[]){ command });
}

/* The newest game message the player's client was given, "" when none. */
static cstring_t lp_last(uint32_t player) {
    messageLine_t const *line = &game.clients[player].message.lines[0];
    return line->inuse ? line->text : "";
}

TEST(wc3_lan_pause, a_player_pauses_three_times_and_any_player_resumes) {
    lp_seat(0);
    lp_command(1, "menu_pause_game");
    T_ASSERT(lp_paused);
    FOR_LOOP(i, LP_PLAYERS) T_STREQ(lp_last(i), "Fixture " LP_GUEST " paused <2 left>");
    /* No frame runs while paused, so the line was written to every client at once, not at the next frame. */
    FOR_LOOP(i, LP_PLAYERS) T_ASSERT(!game.clients[i].presentation_dirty);
    /* Every world dims under the HUD while the pause holds. */
    FOR_LOOP(i, LP_PLAYERS) T_ASSERT(game.clients[i].ps.cinefade > 0.5f && game.clients[i].ps.cinefade < 0.7f);
    /* A second pause while one holds does nothing and costs nothing. */
    lp_command(0, "menu_pause_game");
    T_EQ(level.pause.used[0], 0);
    lp_command(0, "menu_resume_game");
    T_ASSERT(!lp_paused);
    FOR_LOOP(i, LP_PLAYERS) T_STREQ(lp_last(i), "Fixture " LP_HOST " resumed");
    FOR_LOOP(i, LP_PLAYERS) T_ASSERT(game.clients[i].ps.cinefade == 0.0f);
    lp_command(1, "menu_pause_game");
    T_STREQ(lp_last(0), "Fixture " LP_GUEST " paused <1 left>");
    lp_command(1, "menu_resume_game");
    lp_command(1, "menu_pause_game");
    T_STREQ(lp_last(0), "Fixture " LP_GUEST " paused <0 left>");
    /* Out of timeouts the guest's own pause may still be resumed by anyone, the guest included. */
    T_ASSERT(G_PauseAllowed(game.clients + 1));
    lp_command(1, "menu_resume_game");
    T_ASSERT(!lp_paused);
    T_ASSERT(!G_PauseAllowed(game.clients + 1));
    lp_command(1, "menu_pause_game");
    T_ASSERT(!lp_paused);
    /* The host's three are its own. */
    T_ASSERT(G_PauseAllowed(game.clients + 0));
    lp_command(0, "menu_pause_game");
    T_ASSERT(lp_paused);
    T_STREQ(lp_last(1), "Fixture " LP_HOST " paused <2 left>");
    lp_end();
}

TEST(wc3_lan_pause, observers_never_pause_and_only_a_referee_resumes_a_referee) {
    lp_seat(WC3_MAP_OBSERVERS);
    lp_command(LP_WATCHER, "menu_pause_game");
    T_ASSERT(!lp_paused);
    lp_command(0, "menu_pause_game");
    lp_command(LP_WATCHER, "menu_resume_game");
    T_ASSERT(lp_paused);
    lp_end();

    lp_seat(WC3_MAP_REFEREES);
    lp_command(LP_WATCHER, "menu_pause_game");
    T_ASSERT(lp_paused);
    /* A referee's name is plain, as an observer's is in chat, and its pause counts no timeout. */
    T_STREQ(lp_last(0), "Fixture Obs paused");
    T_EQ(level.pause.used[LP_WATCHER], 0);
    lp_command(0, "menu_resume_game");
    T_ASSERT(lp_paused);
    lp_command(LP_WATCHER, "menu_resume_game");
    T_ASSERT(!lp_paused);
    T_STREQ(lp_last(1), "Fixture Obs resumed");
    /* A referee resumes a player's pause too. */
    lp_command(1, "menu_pause_game");
    lp_command(LP_WATCHER, "menu_resume_game");
    T_ASSERT(!lp_paused);
    lp_end();
}

/* 1.29.2 took no click into the paused world; chat went on. */
TEST(wc3_lan_pause, a_paused_game_takes_no_selection_and_chat_goes_on) {
    char number[16];
    edict_t *footman;
    lp_seat(0);
    footman = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 0, 0);
    footman->s.player = 1;
    footman->svflags |= SVF_MONSTER;
    snprintf(number, sizeof(number), "%u", footman->s.number);
    lp_command(0, "menu_pause_game");
    G_ClientCommand(G_GetPlayerEntityByNumber(1), 2, (cstring_t[]){ "select", number });
    T_ASSERT(!G_IsEntitySelected(game.clients + 1, footman));
    G_ClientCommand(G_GetPlayerEntityByNumber(1), 2, (cstring_t[]){ "say", "still here" });
    T_ASSERT(strstr(UI_TestChatLine(game.clients, 0), "still here") != NULL);
    T_ASSERT(!game.clients[0].presentation_dirty);
    lp_command(1, "menu_resume_game");
    G_ClientCommand(G_GetPlayerEntityByNumber(1), 2, (cstring_t[]){ "select", number });
    T_ASSERT(G_IsEntitySelected(game.clients + 1, footman));
    lp_end();
}

/* The menu's first button: Pause Game, Resume Game while paused, hidden in a single-player game, whose menu pauses. A
 * pause rewrites the menus open on their main panel and leaves one on another panel where it is. */
TEST(wc3_lan_pause, open_menus_turn_pause_game_into_resume_game) {
    EscMenuMainPanelGame_t old_menu = hud.menu;
    EscMenuOptionsPanel_t old_options = hud.options;
    __typeof__(gi.Write) old_write = gi.Write;
    __typeof__(gi.unicast) old_unicast = gi.unicast;
    frameDef_t *root, *backdrop;
    lp_seat(0);
    UI_ResetHud();
    root = UI_Spawn(FT_FRAME, NULL);
    backdrop = UI_Spawn(FT_FRAME, root);
    hud.menu.EscMenuMainPanel = root, hud.menu.EscMenuBackdrop = backdrop;
    hud.menu.MainPanel = UI_Spawn(FT_FRAME, backdrop);
    hud.menu.PauseButton = UI_Spawn(FT_GLUETEXTBUTTON, hud.menu.MainPanel);
    hud.menu.PauseButtonText = UI_Spawn(FT_TEXT, hud.menu.PauseButton);
    hud.menu.ReturnButton = UI_Spawn(FT_GLUETEXTBUTTON, hud.menu.MainPanel);
    hud.options.EscMenuOptionsPanel = UI_Spawn(FT_FRAME, backdrop);
    hud.options.OptionsPanel = UI_Spawn(FT_FRAME, hud.options.EscMenuOptionsPanel);
    gi.Write = lp_write, gi.unicast = lp_unicast;
    lp_state = lp_refreshes = lp_opens = 0;

    lp_command(0, "menu");
    T_ASSERT(!hud.menu.PauseButton->hidden && !hud.menu.PauseButton->disabled);
    T_STREQ(hud.menu.PauseButtonText->Text, "Fixture Pause Game");
    T_STREQ(hud.menu.PauseButton->OnClick, "menu_pause_game");
    lp_command(1, "menu");
    lp_command(1, "wc3_menu_options");
    lp_command(LP_WATCHER, "menu");
    T_ASSERT(hud.menu.PauseButton->disabled);
    lp_opens = lp_refreshes = 0;
    lp_command(0, "menu_pause_game");
    /* The host's and the observer's menus are on their main panel; the guest's Options page stays as it is. */
    T_EQ(lp_refreshes, 2u);
    T_EQ(lp_opens, 2u);
    lp_command(0, "menu");
    T_STREQ(hud.menu.PauseButtonText->Text, "Fixture Resume Game");
    T_STREQ(hud.menu.PauseButton->OnClick, "menu_resume_game");

    /* One human (an observer counts as one, G_IsSinglePlayer): the single-player menu pauses by being open, and its
     * Pause Game stays hidden. */
    lp_command(0, "menu_resume_game");
    lp_info.players[1].used = lp_info.players[LP_WATCHER].lobbyObserver = false;
    lp_command(0, "menu");
    T_ASSERT(hud.menu.PauseButton->hidden);

    gi.Write = old_write, gi.unicast = old_unicast;
    hud.menu = old_menu, hud.options = old_options;
    lp_end();
}
#endif
