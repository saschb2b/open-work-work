#ifdef BZ_TESTS
#include "shared/test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
#include "../hud/score_screen_table.h"

void setup_test_world(void);
bool run_test_jass(cstring_t script);
void G_TestResetScoreTransition(void);
bool G_TestScoreRow(uint32_t slot, wc3ScorePlayerSnapshot_t const *player);

/* Minimal score-screen FDF tree so UI_ShowScoreScreen succeeds in headless fixture tests. */
static void dq_setup_score_hud(void) {
    UI_ClearTemplates();
    memset(&hud, 0, sizeof(hud));
    frameDef_t *root = hud.score.ScoreScreenFrame = UI_Spawn(FT_FRAME, NULL);
    hud.score.ScoreScreenBackground = UI_Spawn(FT_SPRITE, root);
    hud.score.ScoreScreenPageTab = UI_Spawn(FT_SPRITE, root);
    hud.score.ScoreScreenRaceArt = UI_Spawn(FT_SPRITE, root);
    hud.score.ScoreScreen4ColumnFrame = UI_Spawn(FT_FRAME, root);
    hud.score.ScoreScreen5ColumnFrame = UI_Spawn(FT_FRAME, root);
    hud.score.ScoreScreenTabTextSelected = UI_Spawn(FT_TEXT, root);
    FOR_LOOP(i, 4) {
        hud.score.ScoreScreenTabText[i] = UI_Spawn(FT_TEXT, root);
        hud.score.ScoreScreen4ColumnHeader[i] = UI_Spawn(FT_TEXT, root);
        hud.score.ScoreScreen4ColumnButton[i] = UI_Spawn(FT_CHECKBOX, root);
    }
    FOR_LOOP(i, 5) {
        hud.score.ScoreScreen5ColumnHeader[i] = UI_Spawn(FT_TEXT, root);
        hud.score.ScoreScreen5ColumnButton[i] = UI_Spawn(FT_CHECKBOX, root);
    }
    wc3ScorePlayerSnapshot_t dummy = { .number = 0, .race = 1, .name = "Player" };
    FOR_LOOP(i, WC3_SCORE_VISIBLE_ROWS) G_TestScoreRow(i, &dummy);
}

static void dq_teardown_score_hud(void) {
    UI_ClearTemplates();
    memset(&hud, 0, sizeof(hud));
}

/* A result callback can clear the dialog and reuse the button slot during the click. */
TEST(wc3_dialog_quit, defeat_choice_keeps_its_score_flag_across_callbacks) {
    setup_test_world();
    strlcpy(level.map_path, "Maps/Melee/Test.w3m", sizeof(level.map_path));
    game.clients[0].ps.number = 0;
    g_edicts[0].client = game.clients;
    T_ASSERT(run_test_jass(
        "globals\n"
        " dialog d = null\n"
        "endglobals\n"
        "function picked takes nothing returns nothing\n"
        " call DialogClear(d)\n"
        " call DialogAddButton(d, \"Again\", 0)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        " local trigger t = CreateTrigger()\n"
        " set d = DialogCreate()\n"
        " call TriggerRegisterDialogButtonEvent(t, DialogAddQuitButton(d, true, \"Quit Game\", 0))\n"
        " call TriggerAddAction(t, function picked)\n"
        "endfunction\n"));
    T_ASSERT(G_RemovePlayerWithResult(0, 1));
    jassDialog_t *dialog = level.dialogs;
    jassDialogButton_t *button = level.dialog_buttons;
    T_ASSERT(button->quit && button->score_screen);
    dialog->visible_players = 1;
    level.script_paused = true;
    G_JassDialogClick(g_edicts, dialog->id, button->id);
    level.script_paused = false;
    T_STREQ(button->text, "Again");
    T_ASSERT(G_ScoreTransitionPending());
    G_TestResetScoreTransition();
}

static int dq_returns, dq_finishes, dq_sends, dq_leaves;
static edict_t *dq_left_ent;
static uint32_t dq_score_opens[2];
static uint32_t dq_win_state, dq_win_op, dq_win_id;
static char dq_hotkeys[8];
static uint32_t dq_hotkey_count;

static void dq_return(sessionAction_t action, cstring_t target) {
    T_EQ(action, SESSION_MENU);
    T_STREQ(target, "menu_game_ended");
    ++dq_returns;
}
static bool dq_host_only(edict_t *ent) { return ent == &g_edicts[0]; }
static bool dq_finish_replay(void) { ++dq_finishes; return true; }
static uint32_t dq_send_storage(gameStorageKind_t kind, cstring_t name, uint32_t clients) {
    (void)kind; (void)name; (void)clients;
    ++dq_sends;
    return 1;
}
static void dq_leave_client(edict_t *ent) { ++dq_leaves; dq_left_ent = ent; }
static void dq_write(pfWriteType_t type, void const *data) {
    int32_t const v = type == PF_BYTE || type == PF_LONG ? *(int32_t const *)data : -1;
    if (type == PF_UIWINDOWFRAME) {
        uiFrame_t const *f = data;
        if (f && f->flags.type == FT_GLUETEXTBUTTON && f->onclick && dq_hotkey_count < sizeof(dq_hotkeys))
            dq_hotkeys[dq_hotkey_count++] = (char)f->hotkey;
    }
    if (dq_win_state == 0) dq_win_state = type == PF_BYTE && v == svc_window ? 1 : 0;
    else if (dq_win_state == 1) dq_win_op = (uint32_t)v, dq_win_state = 2;
    else if (dq_win_state == 2) dq_win_id = (uint32_t)v, dq_win_state = 3;
}
static void dq_unicast(edict_t *ent) {
    if (dq_win_state == 3 && dq_win_op == UI_WINDOW_OPEN && dq_win_id == BZ_WC3_WINDOW_SCORE && ent && ent->client) {
        uint32_t const slot = (uint32_t)(ent->client - game.clients);
        if (slot < 2) dq_score_opens[slot]++;
    }
    dq_win_state = 0;
}

/* EndGame is session-wide. One guest's direct quit must drop only that guest, never sending the host to the menu. */
TEST(wc3_dialog_quit, only_a_visible_single_player_quit_can_skip_scores) {
    __typeof__(gi.RequestSession) request = gi.RequestSession;
    __typeof__(gi.ClientIsLocal) local = gi.ClientIsLocal;
    __typeof__(gi.LeaveClient) leave = gi.LeaveClient;
    mapInfo_t map = { 0 };
    setup_test_world();
    strlcpy(level.map_path, "Maps/Melee/Test.w3m", sizeof(level.map_path));
    mapInfo_t const *saved = level.mapinfo;
    level.mapinfo = &map;
    FOR_LOOP(i, 2) {
        map.players[i].used = true;
        map.players[i].playerType = kPlayerTypeHuman;
    }
    game.clients[0].ps.number = 0;
    game.clients[1].ps.number = 1;
    game.clients[0].connected = game.clients[1].connected = true;
    g_edicts[0].client = &game.clients[0];
    g_edicts[1].client = &game.clients[1];
    jassDialog_t *d = G_JassDialogCreate();
    jassDialogButtonOptions_t opts = { .quit = true };
    jassDialogButton_t *quit = G_JassDialogAddButton(d, "Exit", &opts);
    jassDialogButton_t *stay = G_JassDialogAddButton(d, "Exit", NULL);
    gi.RequestSession = dq_return;
    gi.ClientIsLocal = dq_host_only;
    gi.LeaveClient = dq_leave_client;
    dq_returns = dq_leaves = 0;
    dq_left_ent = NULL;
    /* Guest clicking quit(doScoreScreen=false) drops only the guest and never ends the host's session. */
    d->visible_players = 2;
    G_JassDialogClick(&g_edicts[1], d->id, quit->id);
    T_EQ(dq_returns, 0);
    T_EQ(dq_leaves, 1);
    T_EQ(dq_left_ent, &g_edicts[1]);
    map.players[1].used = false;
    game.clients[1].connected = false;
    d->visible_players = 1;
    G_JassDialogClick(g_edicts, d->id, stay->id);
    G_JassDialogClick(g_edicts, d->id, quit->id);
    T_EQ(dq_returns, 0);
    d->visible_players = 1;
    G_JassDialogClick(g_edicts, d->id, quit->id);
    G_JassDialogClick(g_edicts, d->id, quit->id);
    gi.RequestSession = request;
    gi.ClientIsLocal = local;
    gi.LeaveClient = leave;
    level.mapinfo = saved;
    T_ASSERT(!G_ScoreTransitionPending());
    T_EQ(dq_returns, 1);
}

/* LAN guest clicking a defeat Quit Game (doScoreScreen=true) gets only its own score screen while the host keeps
 * playing; EVENT_DIALOG_BUTTON_CLICK still fires, tabs/sort work, and OK leaves without ending the host's game. */
TEST(wc3_dialog_quit, multiplayer_guest_quit_shows_only_guest_scores_and_keeps_host_playing) {
    __typeof__(gi.RequestSession) old_session = gi.RequestSession;
    __typeof__(gi.ClientIsLocal) old_local = gi.ClientIsLocal;
    __typeof__(gi.FinishReplay) old_finish = gi.FinishReplay;
    __typeof__(gi.SendStorage) old_send = gi.SendStorage;
    __typeof__(gi.LeaveClient) old_leave = gi.LeaveClient;
    __typeof__(gi.Write) old_write = gi.Write;
    __typeof__(gi.unicast) old_unicast = gi.unicast;
    mapInfo_t map = { 0 };
    setup_test_world();
    dq_setup_score_hud();
    strlcpy(level.map_path, "Maps/Melee/Test.w3m", sizeof(level.map_path));
    mapInfo_t const *saved = level.mapinfo;
    level.mapinfo = &map;
    FOR_LOOP(i, 2) {
        map.players[i].used = true;
        map.players[i].playerType = kPlayerTypeHuman;
        game.clients[i].ps.number = i;
        game.clients[i].connected = true;
        g_edicts[i].client = &game.clients[i];
    }
    T_ASSERT(run_test_jass(
        "globals\n"
        " dialog d = null\n"
        "endglobals\n"
        "function on_quit takes nothing returns nothing\n"
        " call SetPlayerState(Player(1), PLAYER_STATE_RESOURCE_GOLD, 777)\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        " local trigger t = CreateTrigger()\n"
        " set d = DialogCreate()\n"
        " call TriggerRegisterDialogButtonEvent(t, DialogAddQuitButton(d, true, \"Quit Game\", 'Q'))\n"
        " call TriggerAddAction(t, function on_quit)\n"
        "endfunction\n"));
    T_ASSERT(G_RemovePlayerWithResult(1, 1));
    gi.RequestSession = dq_return;
    gi.ClientIsLocal = dq_host_only;
    gi.FinishReplay = dq_finish_replay;
    gi.SendStorage = dq_send_storage;
    gi.LeaveClient = dq_leave_client;
    gi.Write = dq_write;
    gi.unicast = dq_unicast;
    dq_returns = dq_finishes = dq_sends = dq_leaves = dq_win_state = 0;
    dq_left_ent = NULL;
    dq_score_opens[0] = dq_score_opens[1] = 0;

    jassDialog_t *d = level.dialogs;
    jassDialogButton_t *b = level.dialog_buttons;
    d->visible_players = 1u << 1;
    G_JassDialogClick(&g_edicts[1], d->id, b->id);
    G_RunEvents();
    jass_runevents(level.vm);
    G_FlushScoreTransition();

    /* EVENT_DIALOG_BUTTON_CLICK ran, only guest sees Overview, host keeps playing and replay keeps recording. */
    T_EQ(game.clients[1].ps.stats[PLAYERSTATE_RESOURCE_GOLD], 777u);
    T_EQ(dq_score_opens[0], 0u);
    T_EQ(dq_score_opens[1], 1u);
    T_ASSERT(!G_ScoreTransitionAwaiting(&g_edicts[0]));
    T_ASSERT(G_ScoreTransitionAwaiting(&g_edicts[1]));
    T_ASSERT(!G_ScoreTransitionPending());
    T_ASSERT(!G_ScoreTransitionTerminal());
    T_EQ(dq_finishes, 0);
    T_EQ(dq_returns, 0);
    T_EQ(dq_leaves, 0);

    /* Guest can switch tabs and sort while viewing its per-player score screen. */
    G_ScoreTransitionSelectTab(&g_edicts[1], 1);
    T_EQ(dq_score_opens[1], 2u);
    G_ScoreTransitionSort(&g_edicts[1], 0);
    T_EQ(dq_score_opens[1], 3u);

    /* Guest OK drops only guest; host is never sent back to the menu. */
    G_ScoreTransitionContinue(&g_edicts[1]);
    T_ASSERT(!G_ScoreTransitionAwaiting(&g_edicts[1]));
    T_EQ(dq_returns, 0);
    T_EQ(dq_leaves, 1);
    T_EQ(dq_left_ent, &g_edicts[1]);

    G_TestResetScoreTransition();
    dq_teardown_score_hud();
    gi.RequestSession = old_session;
    gi.ClientIsLocal = old_local;
    gi.FinishReplay = old_finish;
    gi.SendStorage = old_send;
    gi.LeaveClient = old_leave;
    gi.Write = old_write;
    gi.unicast = old_unicast;
    level.mapinfo = saved;
}

/* LAN host clicking a defeat Quit Game (doScoreScreen=true) while a guest is connected shows the host's score screen
 * without pulling the guest out; when the guest also quits to scores, the replay finishes for both. */
TEST(wc3_dialog_quit, multiplayer_host_quit_opens_host_scores_and_both_quitting_finishes_replay) {
    __typeof__(gi.RequestSession) old_session = gi.RequestSession;
    __typeof__(gi.ClientIsLocal) old_local = gi.ClientIsLocal;
    __typeof__(gi.FinishReplay) old_finish = gi.FinishReplay;
    __typeof__(gi.SendStorage) old_send = gi.SendStorage;
    __typeof__(gi.LeaveClient) old_leave = gi.LeaveClient;
    __typeof__(gi.Write) old_write = gi.Write;
    __typeof__(gi.unicast) old_unicast = gi.unicast;
    mapInfo_t map = { 0 };
    setup_test_world();
    dq_setup_score_hud();
    strlcpy(level.map_path, "Maps/Melee/Test.w3m", sizeof(level.map_path));
    mapInfo_t const *saved = level.mapinfo;
    level.mapinfo = &map;
    FOR_LOOP(i, 2) {
        map.players[i].used = true;
        map.players[i].playerType = kPlayerTypeHuman;
        game.clients[i].ps.number = i;
        game.clients[i].connected = true;
        g_edicts[i].client = &game.clients[i];
    }
    gi.RequestSession = dq_return;
    gi.ClientIsLocal = dq_host_only;
    gi.FinishReplay = dq_finish_replay;
    gi.SendStorage = dq_send_storage;
    gi.LeaveClient = dq_leave_client;
    gi.Write = dq_write;
    gi.unicast = dq_unicast;
    dq_returns = dq_finishes = dq_sends = dq_leaves = dq_win_state = 0;
    dq_left_ent = NULL;
    dq_score_opens[0] = dq_score_opens[1] = 0;

    jassDialog_t *d = G_JassDialogCreate();
    jassDialogButtonOptions_t opts = { .quit = true, .score_screen = true };
    jassDialogButton_t *quit = G_JassDialogAddButton(d, "Quit Game", &opts);
    d->visible_players = 0x3u;

    /* Host loses and clicks Quit Game: only host opens Overview while guest is still in game. */
    G_JassDialogClick(&g_edicts[0], d->id, quit->id);
    G_FlushScoreTransition();
    T_EQ(dq_score_opens[0], 1u);
    T_EQ(dq_score_opens[1], 0u);
    T_ASSERT(G_ScoreTransitionAwaiting(&g_edicts[0]));
    T_ASSERT(!G_ScoreTransitionAwaiting(&g_edicts[1]));
    T_EQ(dq_finishes, 0);
    T_EQ(dq_returns, 0);

    /* Guest now also clicks Quit Game: all connected clients are on scores, so the replay finishes and is offered. */
    G_JassDialogClick(&g_edicts[1], d->id, quit->id);
    G_FlushScoreTransition();
    T_ASSERT(G_ScoreTransitionAwaiting(&g_edicts[1]));
    T_EQ(dq_finishes, 1);
    T_EQ(dq_sends, 1);
    wc3ScoreView_t const *host_view = G_ScoreViewer(&g_edicts[0], NULL);
    wc3ScoreView_t const *guest_view = G_ScoreViewer(&g_edicts[1], NULL);
    T_NOT_NULL(host_view);
    T_NOT_NULL(guest_view);
    if (host_view && guest_view) {
        T_EQ(host_view->replay, (uint8_t)WC3_SCORE_REPLAY_OFFER);
        T_EQ(guest_view->replay, (uint8_t)WC3_SCORE_REPLAY_WAITING);
    }

    /* Guest OK drops only guest; host stays on Overview until host clicks OK. */
    G_ScoreTransitionContinue(&g_edicts[1]);
    T_ASSERT(!G_ScoreTransitionAwaiting(&g_edicts[1]));
    T_ASSERT(G_ScoreTransitionAwaiting(&g_edicts[0]));
    T_EQ(dq_leaves, 1);
    T_EQ(dq_left_ent, &g_edicts[1]);
    T_EQ(dq_returns, 0);

    /* Host OK ends the local host session to menu_game_ended. */
    G_ScoreTransitionContinue(&g_edicts[0]);
    T_ASSERT(!G_ScoreTransitionAwaiting(&g_edicts[0]));
    T_EQ(dq_returns, 1);

    G_TestResetScoreTransition();
    dq_teardown_score_hud();
    gi.RequestSession = old_session;
    gi.ClientIsLocal = old_local;
    gi.FinishReplay = old_finish;
    gi.SendStorage = old_send;
    gi.LeaveClient = old_leave;
    gi.Write = old_write;
    gi.unicast = old_unicast;
    level.mapinfo = saved;
}

/* Guest menu_quit_game and gameresult_quit leave only that guest instead of shutting down the host's server. */
TEST(wc3_dialog_quit, multiplayer_guest_menu_and_result_quit_never_shutdown_host) {
    __typeof__(gi.RequestSession) old_session = gi.RequestSession;
    __typeof__(gi.ClientIsLocal) old_local = gi.ClientIsLocal;
    __typeof__(gi.LeaveClient) old_leave = gi.LeaveClient;
    __typeof__(gi.Write) old_write = gi.Write;
    __typeof__(gi.unicast) old_unicast = gi.unicast;
    mapInfo_t map = { 0 };
    setup_test_world();
    dq_setup_score_hud();
    strlcpy(level.map_path, "Maps/Melee/Test.w3m", sizeof(level.map_path));
    mapInfo_t const *saved = level.mapinfo;
    level.mapinfo = &map;
    FOR_LOOP(i, 2) {
        map.players[i].used = true;
        map.players[i].playerType = kPlayerTypeHuman;
        game.clients[i].ps.number = i;
        game.clients[i].connected = true;
        g_edicts[i].client = &game.clients[i];
    }
    gi.RequestSession = dq_return;
    gi.ClientIsLocal = dq_host_only;
    gi.LeaveClient = dq_leave_client;
    gi.Write = dq_write;
    gi.unicast = dq_unicast;
    dq_returns = dq_leaves = dq_win_state = 0;
    dq_left_ent = NULL;
    dq_score_opens[0] = dq_score_opens[1] = 0;

    G_ClientCommand(&g_edicts[1], 1, (cstring_t[]){ "menu_quit_game" });
    T_EQ(dq_returns, 0);
    T_EQ(dq_leaves, 1);
    T_EQ(dq_left_ent, &g_edicts[1]);

    dq_leaves = 0; dq_left_ent = NULL;
    G_ClientCommand(&g_edicts[1], 1, (cstring_t[]){ "gameresult_quit" });
    G_FlushScoreTransition();
    T_EQ(dq_score_opens[0], 0u);
    T_EQ(dq_score_opens[1], 1u);
    T_EQ(dq_returns, 0);
    G_ScoreTransitionContinue(&g_edicts[1]);
    T_EQ(dq_leaves, 1);
    T_EQ(dq_returns, 0);

    G_TestResetScoreTransition();
    dq_teardown_score_hud();
    gi.RequestSession = old_session;
    gi.ClientIsLocal = old_local;
    gi.LeaveClient = old_leave;
    gi.Write = old_write;
    gi.unicast = old_unicast;
    level.mapinfo = saved;
}

/* Retail 1.29.2 resolves GetLocalizedHotkey from UI\MiscUI.txt [Hotkeys] and binds ScriptDialog button hotkeys. */
TEST(wc3_dialog_quit, localized_hotkey_and_dialog_button_shortcut_binding) {
    __typeof__(gi.Write) old_write = gi.Write;
    __typeof__(gi.unicast) old_unicast = gi.unicast;
    setup_test_world();
    game.clients[0].ps.number = 0;
    g_edicts[0].client = &game.clients[0];
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        " local dialog d = DialogCreate()\n"
        " call BJassAssert(GetLocalizedHotkey(\"GAMEOVER_QUIT_GAME\") == 'Q', \"quit hotkey\")\n"
        " call BJassAssert(GetLocalizedHotkey(\"GAMEOVER_OK\") == 'O', \"ok hotkey\")\n"
        " call BJassAssert(GetLocalizedHotkey(\"GAMEOVER_CONTINUE_GAME\") == 'C', \"continue hotkey\")\n"
        " call BJassAssert(GetLocalizedHotkey(\"GAMEOVER_DEFEAT_MSG\") == 0, \"non-hotkey\")\n"
        " call BJassAssert(GetLocalizedHotkey(\"NO_SUCH_KEY\") == 0, \"missing hotkey\")\n"
        " call DialogAddButton(d, \"Continue\", GetLocalizedHotkey(\"GAMEOVER_CONTINUE_GAME\"))\n"
        " call DialogAddQuitButton(d, true, \"Quit Game\", GetLocalizedHotkey(\"GAMEOVER_QUIT_GAME\"))\n"
        " call DialogAddButton(d, \"Plain\", 0)\n"
        "endfunction\n"));
    gi.Write = dq_write;
    gi.unicast = dq_unicast;
    dq_hotkey_count = 0;
    memset(dq_hotkeys, 0, sizeof(dq_hotkeys));
    UI_JassDialogShow(&g_edicts[0], level.dialogs);
    gi.Write = old_write;
    gi.unicast = old_unicast;
    T_EQ(dq_hotkey_count, 3u);
    T_EQ(dq_hotkeys[0], 'C');
    T_EQ(dq_hotkeys[1], 'Q');
    T_EQ(dq_hotkeys[2], 0);
}

/* Quit flags, score-screen flag, and hotkey survive WriteGame/ReadGame without bumping save_version. */
TEST(wc3_dialog_quit, save_round_trip_preserves_quit_flags_and_hotkeys) {
    cstring_t filename = Test_TempPath("wc3-dialog-quit-save.bin");
    setup_test_world();
    T_ASSERT(run_test_jass(
        "function main takes nothing returns nothing\n"
        " local dialog d = DialogCreate()\n"
        " call DialogAddQuitButton(d, true, \"Quit Score\", 'Q')\n"
        " call DialogAddQuitButton(d, false, \"Quit Direct\", 'X')\n"
        "endfunction\n"));
    uint32_t const id0 = level.dialog_buttons[0].id;
    uint32_t const id1 = level.dialog_buttons[1].id;
    T_ASSERT(WriteGame(filename));
    G_JassDialogClear(level.dialogs);
    T_ASSERT(ReadGame(filename));
    jassDialogButton_t *b0 = G_JassDialogButtonById(id0);
    jassDialogButton_t *b1 = G_JassDialogButtonById(id1);
    T_NOT_NULL(b0);
    T_NOT_NULL(b1);
    if (b0 && b1) {
        T_ASSERT(b0->quit && b0->score_screen);
        T_EQ(b0->hotkey, 'Q');
        T_ASSERT(b1->quit && !b1->score_screen);
        T_EQ(b1->hotkey, 'X');
    }
    remove(filename);
}

/* Missing ScoreScreen FDF fails open per player: guest drops only itself, host returns to menu_game_ended. */
TEST(wc3_dialog_quit, multiplayer_missing_score_fdf_fails_open_per_player) {
    __typeof__(gi.RequestSession) old_session = gi.RequestSession;
    __typeof__(gi.ClientIsLocal) old_local = gi.ClientIsLocal;
    __typeof__(gi.LeaveClient) old_leave = gi.LeaveClient;
    mapInfo_t map = { 0 };
    setup_test_world();
    dq_teardown_score_hud(); /* no ScoreScreenFrame */
    strlcpy(level.map_path, "Maps/Melee/Test.w3m", sizeof(level.map_path));
    mapInfo_t const *saved = level.mapinfo;
    level.mapinfo = &map;
    FOR_LOOP(i, 2) {
        map.players[i].used = true;
        map.players[i].playerType = kPlayerTypeHuman;
        game.clients[i].ps.number = i;
        game.clients[i].connected = true;
        g_edicts[i].client = &game.clients[i];
    }
    gi.RequestSession = dq_return;
    gi.ClientIsLocal = dq_host_only;
    gi.LeaveClient = dq_leave_client;
    dq_returns = dq_leaves = 0;
    dq_left_ent = NULL;

    jassDialog_t *d = G_JassDialogCreate();
    jassDialogButtonOptions_t opts = { .quit = true, .score_screen = true };
    jassDialogButton_t *quit = G_JassDialogAddButton(d, "Quit Game", &opts);
    d->visible_players = 0x3u;

    G_JassDialogClick(&g_edicts[1], d->id, quit->id);
    G_FlushScoreTransition();
    T_EQ(dq_leaves, 1);
    T_EQ(dq_left_ent, &g_edicts[1]);
    T_EQ(dq_returns, 0);

    G_JassDialogClick(&g_edicts[0], d->id, quit->id);
    G_FlushScoreTransition();
    T_EQ(dq_returns, 1);

    G_TestResetScoreTransition();
    gi.RequestSession = old_session;
    gi.ClientIsLocal = old_local;
    gi.LeaveClient = old_leave;
    level.mapinfo = saved;
}

/* When only the host remains connected in a multiplayer game, Quit Game uses the session score transition. */
TEST(wc3_dialog_quit, multiplayer_last_connected_host_uses_session_score_transition) {
    __typeof__(gi.RequestSession) old_session = gi.RequestSession;
    __typeof__(gi.ClientIsLocal) old_local = gi.ClientIsLocal;
    __typeof__(gi.FinishReplay) old_finish = gi.FinishReplay;
    __typeof__(gi.SendStorage) old_send = gi.SendStorage;
    __typeof__(gi.Write) old_write = gi.Write;
    __typeof__(gi.unicast) old_unicast = gi.unicast;
    mapInfo_t map = { 0 };
    setup_test_world();
    dq_setup_score_hud();
    strlcpy(level.map_path, "Maps/Melee/Test.w3m", sizeof(level.map_path));
    mapInfo_t const *saved = level.mapinfo;
    level.mapinfo = &map;
    FOR_LOOP(i, 2) {
        map.players[i].used = true;
        map.players[i].playerType = kPlayerTypeHuman;
        game.clients[i].ps.number = i;
        g_edicts[i].client = &game.clients[i];
    }
    game.clients[0].connected = true;
    game.clients[1].connected = false;
    gi.RequestSession = dq_return;
    gi.ClientIsLocal = dq_host_only;
    gi.FinishReplay = dq_finish_replay;
    gi.SendStorage = dq_send_storage;
    gi.Write = dq_write;
    gi.unicast = dq_unicast;
    dq_returns = dq_finishes = dq_sends = dq_win_state = 0;
    dq_score_opens[0] = dq_score_opens[1] = 0;

    jassDialog_t *d = G_JassDialogCreate();
    jassDialogButtonOptions_t opts = { .quit = true, .score_screen = true };
    jassDialogButton_t *quit = G_JassDialogAddButton(d, "Quit Game", &opts);
    d->visible_players = 1u;
    G_JassDialogClick(&g_edicts[0], d->id, quit->id);
    T_ASSERT(G_ScoreTransitionPending());
    G_FlushScoreTransition();
    T_EQ(dq_finishes, 1);
    T_ASSERT(G_ScoreTransitionAwaiting(&g_edicts[0]));
    G_ScoreTransitionContinue(&g_edicts[0]);
    T_EQ(dq_returns, 1);

    G_TestResetScoreTransition();
    dq_teardown_score_hud();
    gi.RequestSession = old_session;
    gi.ClientIsLocal = old_local;
    gi.FinishReplay = old_finish;
    gi.SendStorage = old_send;
    gi.Write = old_write;
    gi.unicast = old_unicast;
    level.mapinfo = saved;
}
#endif
