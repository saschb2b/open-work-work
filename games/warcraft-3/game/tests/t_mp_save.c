#ifdef BZ_TESTS
/*
 * t_mp_save.c — Save Game in a LAN game (issue #554 part 2), as 1.29.2 measured it
 * (docs/games/warcraft-3/multiplayer-save-load.md): a player or a referee saves and an observer does not, each once;
 * Load Game stays disabled; the save goes to the multiplayer saves' folder, whose saves alone the panel lists, with
 * an empty name; saving shows every screen the "Saving Game..." box, white for the saver and green for the others,
 * over the pause's dim, until the frame after.
 */
#include "test.h"
#include "../g_local.h"
#include "common/game_options.h"

void setup_test_world(void);
bool run_test_jass(cstring_t source);

#define MS_PLAYERS 3 // players; host 0 and guest 1 play, player 2 watches
#define MS_WATCHER 2 // player number; an observer, a referee when the lobby set Referees

static mapInfo_t const *ms_saved_mapinfo;
static mapInfo_t ms_info;
static char ms_names[MS_PLAYERS][16] = { "Host", "Guest", "Obs" };
static __typeof__(gi.SetPaused) ms_old_paused;
static __typeof__(gi.Write) ms_old_write;
static __typeof__(gi.unicast) ms_old_unicast;
static __typeof__(gi.RequestSession) ms_old_session;
static EscMenuMainPanelGame_t ms_old_menu;
static EscMenuSaveGamePanel_t ms_old_save_menu;
static FRAMEDEF ms_placeholder;
static sessionAction_t ms_action;
static char ms_arg[64];
/* svc_window headers seen since the last unicast: byte svc_window, byte op, long id */
static uint32_t ms_state, ms_op, ms_id;
static uint32_t ms_opens[MS_PLAYERS], ms_closes[MS_PLAYERS];
static color32_t ms_color[MS_PLAYERS];
static uint32_t ms_sends; /* every unicast, the box's and any other */

static void ms_set_paused(bool paused) { (void)paused; }
static void ms_session(sessionAction_t action, cstring_t arg) {
    ms_action = action;
    snprintf(ms_arg, sizeof(ms_arg), "%s", arg ? arg : "");
}

static void ms_write(pfWriteType_t type, void const *data) {
    int32_t const value = type == PF_BYTE || type == PF_LONG ? *(int32_t const *)data : -1;
    if (ms_state == 0) ms_state = type == PF_BYTE && value == svc_window ? 1 : 0;
    else if (ms_state == 1) ms_op = (uint32_t)value, ms_state = 2;
    else if (ms_state == 2) ms_id = (uint32_t)value, ms_state = 3;
}

/* A splash opened or closed for this player; an open notes its text's colour as written. */
static void ms_unicast(edict_t *ent) {
    uint32_t const player = ent && ent->client ? ent->client->ps.number : MS_PLAYERS;
    if (ms_state == 3 && ms_id == BZ_WC3_WINDOW_SAVE_SPLASH && player < MS_PLAYERS) {
        if (ms_op == UI_WINDOW_OPEN) ms_opens[player]++, ms_color[player] = UI_FindFrame("GameSaveSplashText")->Font.Color;
        else if (ms_op == UI_WINDOW_CLOSE) ms_closes[player]++;
    }
    ms_state = 0, ms_sends++;
}

/* Two humans playing and a third player watching, each with the game menu's Save and Load buttons and a ready save
 * panel (its authored controls stand in as one placeholder, as t_game.c's menu tests do). */
static void ms_seat(uint32_t map_flags) {
    frameDef_t *root, *backdrop;
    setup_test_world();
    ms_saved_mapinfo = level.mapinfo;
    memset(&ms_info, 0, sizeof(ms_info));
    memset(&level.pause, 0, sizeof(level.pause));
    memset(&level.mp_save, 0, sizeof(level.mp_save));
    FOR_LOOP(i, MS_PLAYERS) {
        gameClient_t *client = game.clients + i;
        mapPlayer_t *slot = ms_info.players + i;
        slot->used = i != MS_WATCHER;
        slot->playerType = i == MS_WATCHER ? kPlayerTypeNone : kPlayerTypeHuman;
        slot->lobbyObserver = i == MS_WATCHER;
        client->mapplayer = ms_info.players + i;
        client->ps.number = i, client->ps.color = i, client->ps.name = ms_names[i], client->ps.cinefade = 0;
        client->connected = true;
        client->ps.stats[PLAYERSTATE_OBSERVER] = i == MS_WATCHER;
    }
    level.mapinfo = &ms_info;
    level.setup.map_flags = map_flags;
    ms_old_paused = gi.SetPaused, ms_old_write = gi.Write, ms_old_unicast = gi.unicast;
    ms_old_session = gi.RequestSession;
    gi.SetPaused = ms_set_paused, gi.Write = ms_write, gi.unicast = ms_unicast, gi.RequestSession = ms_session;
    ms_old_menu = hud.menu, ms_old_save_menu = hud.save_menu;
    UI_ResetHud();
    root = UI_Spawn(FT_FRAME, NULL);
    backdrop = UI_Spawn(FT_FRAME, root);
    hud.menu.EscMenuMainPanel = root, hud.menu.EscMenuBackdrop = backdrop;
    hud.menu.MainPanel = UI_Spawn(FT_FRAME, backdrop);
    hud.menu.SaveGameButton = UI_Spawn(FT_GLUETEXTBUTTON, hud.menu.MainPanel);
    hud.menu.LoadGameButton = UI_Spawn(FT_GLUETEXTBUTTON, hud.menu.MainPanel);
    hud.menu.ReturnButton = UI_Spawn(FT_GLUETEXTBUTTON, hud.menu.MainPanel);
    memset(&ms_placeholder, 0, sizeof(ms_placeholder));
    hud.save_menu.EscMenuSaveGamePanel = hud.save_menu.EscMenuSaveLoadContainer = &ms_placeholder;
    hud.save_list_art.MapListBox = hud.save_list_art.MapListBoxBackdrop = &ms_placeholder;
    hud.save_list_art.MapListScrollBar = &ms_placeholder;
    hud.save_menu.SaveOnly = hud.save_menu.LoadOnly = &ms_placeholder;
    hud.save_menu.SaveGameFileEditBox = &ms_placeholder;
    hud.save_menu.SaveGameFileEditBoxText = UI_Spawn(FT_TEXT, backdrop);
    hud.save_menu.SaveGameSaveButton = hud.save_menu.SaveGameCancelButton = &ms_placeholder;
    hud.save_menu.SaveGameDeleteButton = UI_Spawn(FT_GLUETEXTBUTTON, backdrop);
    hud.save_menu.LoadGameLoadButton = &ms_placeholder;
    hud.save_menu.LoadGameCancelButton = UI_Spawn(FT_GLUETEXTBUTTON, backdrop);
    UI_InitFrame(&hud.save_list, FT_LISTBOX);
    UI_SetParent(&hud.save_list, hud.save_list_art.MapListBox);
    ms_action = SESSION_NONE, ms_arg[0] = '\0', ms_state = 0;
    memset(ms_opens, 0, sizeof(ms_opens)), memset(ms_closes, 0, sizeof(ms_closes));
}

static void ms_end(void) {
    level.mapinfo = ms_saved_mapinfo;
    level.setup.map_flags = 0;
    memset(&level.pause, 0, sizeof(level.pause));
    memset(&level.mp_save, 0, sizeof(level.mp_save));
    gi.SetPaused = ms_old_paused, gi.Write = ms_old_write, gi.unicast = ms_old_unicast;
    gi.RequestSession = ms_old_session;
    hud.menu = ms_old_menu, hud.save_menu = ms_old_save_menu;
    FOR_LOOP(i, MS_PLAYERS) {
        gameClient_t *client = game.clients + i;
        client->ps.stats[PLAYERSTATE_OBSERVER] = 0, client->mapplayer = NULL, client->ps.cinefade = 0;
    }
}

static void ms_command(uint32_t player, uint32_t argc, cstring_t const *argv) {
    G_ClientCommand(G_GetPlayerEntityByNumber(player), argc, (cstring_t *)argv);
}

/* Opens `player`'s game menu and says whether its Save Game takes a click. */
static bool ms_save_enabled(uint32_t player) {
    ms_command(player, 1, (cstring_t[]){ "menu" });
    return !hud.menu.SaveGameButton->disabled && !strcmp(hud.menu.SaveGameButton->OnClick, "menu_save_game");
}

static void ms_save(uint32_t player, cstring_t name) {
    ms_command(player, 2, (cstring_t[]){ "menu_save_named", name });
}

TEST(wc3_mp_save, players_and_referees_save_observers_do_not_and_load_stays_disabled) {
    ms_seat(WC3_MAP_OBSERVERS);
    T_ASSERT(ms_save_enabled(0));
    T_ASSERT(hud.menu.LoadGameButton->disabled);
    T_ASSERT(ms_save_enabled(1));
    T_ASSERT(!ms_save_enabled(MS_WATCHER));
    ms_save(MS_WATCHER, "ms-observer");
    T_EQ(ms_action, SESSION_NONE);
    ms_end();

    ms_seat(WC3_MAP_REFEREES);
    T_ASSERT(ms_save_enabled(MS_WATCHER));
    T_ASSERT(hud.menu.LoadGameButton->disabled);
    ms_save(MS_WATCHER, "ms-referee");
    T_EQ(ms_action, SESSION_SAVE_MULTIPLAYER);
    T_STREQ(ms_arg, "ms-referee");
    ms_end();
}

/* 1.29.2 kept the saver's Save Game disabled after one save, still 4 minutes later; the other player's stayed. */
TEST(wc3_mp_save, each_player_saves_once_into_the_multiplayer_folder) {
    ms_seat(0);
    ms_save(1, "ms-guest");
    T_EQ(ms_action, SESSION_SAVE_MULTIPLAYER);
    T_STREQ(ms_arg, "ms-guest");
    T_ASSERT(!ms_save_enabled(1));
    ms_action = SESSION_NONE;
    ms_save(1, "ms-guest-again");
    T_EQ(ms_action, SESSION_NONE);
    /* Its panel stays shut too. */
    T_ASSERT(!UI_ShowGameMenuLoad(G_GetPlayerEntityByNumber(1)));
    T_ASSERT(ms_save_enabled(0));
    /* A quick save was not measured in a multiplayer game, so only the panel saves there. */
    ms_command(0, 1, (cstring_t[]){ "menu_save_quick" });
    T_EQ(ms_action, SESSION_NONE);
    ms_save(0, "ms-host");
    T_STREQ(ms_arg, "ms-host");
    ms_end();
}

TEST(wc3_mp_save, saving_shows_every_screen_the_box_until_the_frame_after) {
    ms_seat(0);
    ms_save(1, "ms-splash");
    FOR_LOOP(i, MS_PLAYERS) T_EQ(ms_opens[i], 1u);
    T_ASSERT(UI_FindFrame("GameSaveSplashText") && !strcmp(UI_FindFrame("GameSaveSplashText")->Text, "Fixture Saving Game..."));
    /* The FDF leaves its DialogBackdrop unanchored; the client draws a backdrop only where its points put it. */
    T_ASSERT(UI_FindFrame("GameSaveSplashBackdrop") && UI_FindFrame("GameSaveSplashBackdrop")->AnyPointsSet);
    FOR_LOOP(i, MS_PLAYERS) {
        uint32_t const red = i == 1 ? 255 : 0; /* the saver's white, the others' green */
        T_EQ(ms_color[i].r, red);
        T_EQ(ms_color[i].g, 255);
        T_EQ(ms_color[i].b, red);
    }
    FOR_LOOP(i, MS_PLAYERS) T_ASSERT(game.clients[i].ps.cinefade > 0.5f && game.clients[i].ps.cinefade < 0.7f);
    /* The frame that follows the command carries the box to every client; the one after takes it down. */
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n")); /* G_RunFrame runs its VM */
    level.started = level.scriptsStarted = true;
    globals.RunFrame();
    FOR_LOOP(i, MS_PLAYERS) T_EQ(ms_closes[i], 0u);
    globals.RunFrame();
    FOR_LOOP(i, MS_PLAYERS) T_EQ(ms_closes[i], 1u);
    FOR_LOOP(i, MS_PLAYERS) T_ASSERT(game.clients[i].ps.cinefade == 0.0f);
    level.started = level.scriptsStarted = false;
    ms_end();
}

TEST(wc3_mp_save, a_written_save_tells_no_one_game_saved) {
    /* 1.29.2's screens showed no "Game saved." after a multiplayer save, neither the saver's nor the others'. */
    ms_seat(0);
    ms_save(0, "ms-quiet");
    ms_sends = 0;
    T_ASSERT(G_Checkpoint(GAME_CHECKPOINT_SAVE_COMMITTED, "ms-quiet"));
    T_EQ(ms_sends, 0u);
    ms_end();
}

/* A pause stops the frames that take the box down: a pause right after a save takes it down itself and keeps its own
 * dim, and a save while paused shows no box (what 1.29.2 shows then was not measured). */
TEST(wc3_mp_save, a_pause_takes_the_box_down_and_a_paused_save_shows_none) {
    ms_seat(0);
    ms_save(0, "ms-before-pause");
    ms_command(1, 1, (cstring_t[]){ "menu_pause_game" });
    FOR_LOOP(i, MS_PLAYERS) T_EQ(ms_closes[i], 1u);
    FOR_LOOP(i, MS_PLAYERS) T_ASSERT(game.clients[i].ps.cinefade > 0.5f);
    memset(ms_opens, 0, sizeof(ms_opens));
    ms_save(1, "ms-paused");
    T_EQ(ms_action, SESSION_SAVE_MULTIPLAYER);
    T_STREQ(ms_arg, "ms-paused");
    FOR_LOOP(i, MS_PLAYERS) T_EQ(ms_opens[i], 0u);
    ms_end();
}

/* Each folder holds one save, named after it, at a temporary path of its own: the panel reads its header. */
static bool ms_storage(gameStorageKind_t kind, gameStorageAccess_t access, cstring_t name, string_t out, uint32_t size) {
    char leaf[64];
    if (kind != GAME_STORAGE_SAVE && kind != GAME_STORAGE_MULTIPLAYER_SAVE) return false;
    (void)access;
    snprintf(leaf, sizeof(leaf), "%s-%s.sav", kind == GAME_STORAGE_SAVE ? "single" : "multi", name);
    snprintf(out, size, "%s", Test_TempPath(leaf));
    return true;
}
static uint32_t ms_catalog(gameCatalogKind_t kind, gameCatalogVisit_t visit, void *context) {
    if (kind != GAME_CATALOG_SAVES && kind != GAME_CATALOG_MULTIPLAYER_SAVES) return 0;
    visit(kind == GAME_CATALOG_SAVES ? "ms-single" : "ms-multi", context);
    return 1;
}

/* The multiplayer panel lists the multiplayer saves' folder alone and offers an empty name; a single-player game's
 * lists its own folder and names the save after the map. */
TEST(wc3_mp_save, the_panel_lists_only_multiplayer_saves) {
    __typeof__(gi.StoragePath) old_storage = gi.StoragePath;
    __typeof__(gi.VisitCatalog) old_catalog = gi.VisitCatalog;
    PATHSTR single, multi;
    ms_seat(0);
    gi.StoragePath = ms_storage, gi.VisitCatalog = ms_catalog;
    T_ASSERT(Game_StoragePath(&gi, GAME_STORAGE_SAVE, GAME_STORAGE_WRITE, "ms-single", single, sizeof(single)));
    T_ASSERT(Game_StoragePath(&gi, GAME_STORAGE_MULTIPLAYER_SAVE, GAME_STORAGE_WRITE, "ms-multi", multi, sizeof(multi)));
    T_ASSERT(WriteGame(single));
    T_ASSERT(WriteGame(multi));
    ms_command(0, 1, (cstring_t[]){ "menu_save_game" });
    T_ASSERT(strstr(hud.save_list.Text, "ms-multi") != NULL);
    T_ASSERT(strstr(hud.save_list.Text, "ms-single") == NULL);
    T_STREQ(hud.save_menu.SaveGameFileEditBoxText->Text, "");
    T_ASSERT(hud.save_menu.SaveGameDeleteButton->disabled);

    ms_info.players[1].used = ms_info.players[MS_WATCHER].lobbyObserver = false;
    ms_command(0, 1, (cstring_t[]){ "menu_save_game" });
    T_ASSERT(strstr(hud.save_list.Text, "ms-single") != NULL);
    T_ASSERT(strstr(hud.save_list.Text, "ms-multi") == NULL);
    T_ASSERT(hud.save_menu.SaveGameFileEditBoxText->Text[0] != '\0');
    ms_save(0, "ms-single-again");
    T_EQ(ms_action, SESSION_SAVE_NAMED);
    FOR_LOOP(i, MS_PLAYERS) T_EQ(ms_opens[i], 0u);
    remove(single);
    remove(multi);
    gi.StoragePath = old_storage, gi.VisitCatalog = old_catalog;
    ms_end();
}
#endif
