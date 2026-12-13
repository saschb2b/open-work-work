#ifdef BZ_TESTS
/*
 * t_score_replay.c - the score screen's Save Replay (issue #843), as 1.29.2 measured it
 * (docs/architecture/replays.md#save-replay): offered to a player on this machine once the replay ended with the score
 * screen; its panel lists the replays and saves LastReplay under a name, asking before it overwrites one; Delete asks,
 * then removes; after a save the button is Replay Saved and the panel's commands are refused. The replays are real
 * files in the tests' private home (tests/test_home.c), through the server's GAME_STORAGE_REPLAY.
 */
#include "shared/test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

bool run_test_jass(cstring_t src);
void G_TestResetScoreTransition(void);
void G_TestPresentScoreTransition(void);
extern __typeof__(gi.StoragePath) test_server_storage_path;

#define SVR_LAST "LastReplay" // the replay the server just recorded, as SV_ReplayStop names it
#define SVR_OLD "Older"       // a replay saved before this game

static bool svr_finished, svr_local;
static __typeof__(gi.FinishReplay) svr_old_finish;
static __typeof__(gi.ClientIsLocal) svr_old_local;
static __typeof__(gi.Write) svr_old_write;
static __typeof__(gi.unicast) svr_old_unicast;
static __typeof__(gi.RequestSession) svr_old_session;
/* svc_window headers seen since the last unicast: byte svc_window, byte op, long id */
static uint32_t svr_state, svr_op, svr_id;
static uint32_t svr_opens, svr_closes, svr_asks; /* the panel opened and closed, the box opened */
static char svr_rows[1024], svr_name[64], svr_ask[128], svr_yes[128];
static uint32_t svr_icon; /* the box's DialogIcon image as sent */

static bool svr_finish(void) { return svr_finished; }
static bool svr_is_local(edict_t *ent) { (void)ent; return svr_local; }
static void svr_session(sessionAction_t action, cstring_t arg) { (void)action; (void)arg; }

static void svr_write(pfWriteType_t type, void const *data) {
    int32_t const value = type == PF_BYTE || type == PF_LONG ? *(int32_t const *)data : -1;
    if (svr_state == 0) svr_state = type == PF_BYTE && value == svc_window ? 1 : 0;
    else if (svr_state == 1) svr_op = (uint32_t)value, svr_state = 2;
    else if (svr_state == 2) svr_id = (uint32_t)value, svr_state = 3;
}

/* What a window sent this player shows, read as it went out. */
static void svr_unicast(edict_t *ent) {
    (void)ent;
    if (svr_state == 3 && svr_id == BZ_WC3_WINDOW_SAVE_REPLAY && svr_op == UI_WINDOW_OPEN) {
        svr_opens++;
        snprintf(svr_rows, sizeof(svr_rows), "%s", hud.replay_list.Text ? hud.replay_list.Text : "");
        snprintf(svr_name, sizeof(svr_name), "%s", hud.replay_panel.SaveReplayFileEditBoxText->Text);
    } else if (svr_state == 3 && svr_id == BZ_WC3_WINDOW_SAVE_REPLAY && svr_op == UI_WINDOW_CLOSE) {
        svr_closes++;
    } else if (svr_state == 3 && svr_id == BZ_WC3_WINDOW_REPLAY_ASK && svr_op == UI_WINDOW_OPEN) {
        svr_asks++;
        snprintf(svr_ask, sizeof(svr_ask), "%s", UI_FindFrame("DialogText")->Text);
        snprintf(svr_yes, sizeof(svr_yes), "%s", UI_FindFrame("DialogButtonYes")->OnClick);
        svr_icon = UI_FindFrame("DialogIcon")->Backdrop.Background;
    }
    svr_state = 0;
}

static void svr_file(cstring_t name, cstring_t bytes) {
    PATHSTR path;
    FILE *file;
    T_ASSERT(test_server_storage_path(GAME_STORAGE_REPLAY, GAME_STORAGE_WRITE, name, path, sizeof(path)));
    T_NOT_NULL(file = fopen(path, "wb"));
    fputs(bytes, file);
    fclose(file);
}

/* The replay's bytes, or "" when there is none. */
static cstring_t svr_read(cstring_t name) {
    static char bytes[64];
    PATHSTR path;
    FILE *file;
    bytes[0] = '\0';
    if (!test_server_storage_path(GAME_STORAGE_REPLAY, GAME_STORAGE_READ, name, path, sizeof(path)) ||
        !(file = fopen(path, "rb"))) return bytes;
    bytes[fread(bytes, 1, sizeof(bytes) - 1, file)] = '\0';
    fclose(file);
    return bytes;
}

static void svr_command(uint32_t argc, cstring_t argv[]) { G_ClientCommand(&g_edicts[0], argc, argv); }

/* A finished single-player game on this machine whose score screen is up, LastReplay and an older replay on disk. */
static void svr_begin(bool finished, bool local) {
    T_ASSERT(run_test_jass("function main takes nothing returns nothing\nendfunction\n"));
    G_ResetScriptSave();
    svr_old_finish = gi.FinishReplay, svr_old_local = gi.ClientIsLocal, svr_old_write = gi.Write;
    svr_old_unicast = gi.unicast, svr_old_session = gi.RequestSession;
    gi.FinishReplay = svr_finish, gi.ClientIsLocal = svr_is_local, gi.Write = svr_write, gi.unicast = svr_unicast;
    gi.RequestSession = svr_session;
    svr_finished = finished, svr_local = local;
    svr_state = svr_opens = svr_closes = svr_asks = svr_icon = 0;
    svr_rows[0] = svr_name[0] = svr_ask[0] = svr_yes[0] = '\0';
    svr_file(SVR_LAST, "this game");
    svr_file(SVR_OLD, "an older game");
    game.clients[0].connected = true;
    G_RequestChangeLevel("Maps\\Campaign\\Human03.w3m", true);
    G_TestPresentScoreTransition();
}

static void svr_end(void) {
    G_TestResetScoreTransition();
    gi.FinishReplay = svr_old_finish, gi.ClientIsLocal = svr_old_local, gi.Write = svr_old_write;
    gi.unicast = svr_old_unicast, gi.RequestSession = svr_old_session;
    FOR_LOOP(i, 3) gi.EditStorage(GAME_STORAGE_REPLAY, GAME_STORAGE_REMOVE, ((cstring_t[]){ SVR_OLD, "Mine", SVR_LAST })[i], NULL);
}

/* Share the real score transition and the rows captured at unicast with the folder tests. */
void Test_ReplayPanelBegin(void) { svr_begin(true, true); }
void Test_ReplayGuestBegin(void) { svr_begin(true, false); }
void Test_ReplayPanelEnd(void) { svr_end(); }
cstring_t Test_ReplayRows(void) { return svr_rows; }

TEST(wc3_score_replay, save_replay_opens_the_panel_with_the_replays_and_an_empty_name) {
    cstring_t open[] = { "scorescreen_replay" };
    svr_begin(true, true);
    svr_command(1, open);
    T_EQ(svr_opens, 1u);
    T_ASSERT(strstr(svr_rows, SVR_OLD "\t" SVR_OLD) != NULL);
    T_ASSERT(strstr(svr_rows, SVR_LAST "\t" SVR_LAST) != NULL);
    T_STREQ(svr_name, "");
    svr_end();
}

/* Not recorded here (sv_replay 0), or a LAN guest's score screen: no Save Replay, and its panel is not opened. */
TEST(wc3_score_replay, no_replay_or_another_machine_offers_no_panel) {
    cstring_t open[] = { "scorescreen_replay" };
    svr_begin(false, true);
    svr_command(1, open);
    T_EQ(svr_opens, 0u);
    svr_end();
    svr_begin(true, false);
    svr_command(1, open);
    T_EQ(svr_opens, 0u);
    svr_end();
}

TEST(wc3_score_replay, save_copies_the_replay_and_then_the_panel_is_gone) {
    cstring_t save[] = { "scorescreen_replay_save", " Mine " }, open[] = { "scorescreen_replay" };
    svr_begin(true, true);
    svr_command(2, save);
    T_EQ(svr_asks, 0u);
    T_STREQ(svr_read("Mine"), "this game");
    T_EQ(svr_closes, 1u);
    /* Replay Saved is greyed: neither its panel nor another save follows. */
    svr_command(1, open);
    T_EQ(svr_opens, 0u);
    svr_file("Mine", "kept");
    svr_command(2, save);
    T_STREQ(svr_read("Mine"), "kept");
    svr_end();
}

TEST(wc3_score_replay, saving_over_a_replay_asks_first) {
    cstring_t save[] = { "scorescreen_replay_save", "older" };
    cstring_t yes[] = { "scorescreen_replay_save", "older", "yes" };
    svr_begin(true, true);
    svr_command(2, save);
    T_EQ(svr_asks, 1u);
    T_STREQ(svr_ask, "Fixture overwrite replay '" SVR_OLD "'?"); /* the replay's own name, whatever its case typed */
    T_EQ(svr_icon, UI_LoadTexture("UI\\Widgets\\Glues\\dialogbox-question.blp", false));
    T_ASSERT(svr_icon != 0);
    T_STREQ(svr_yes, UI_WINDOW_CLOSE_COMMAND_PREFIX "scorescreen_replay_save \"" SVR_OLD "\" yes");
    T_STREQ(svr_read(SVR_OLD), "an older game");
    T_EQ(svr_closes, 0u);
    svr_command(3, yes);
    T_STREQ(svr_read(SVR_OLD), "this game");
    T_EQ(svr_closes, 1u);
    svr_end();
}

TEST(wc3_score_replay, delete_asks_then_shows_the_panel_without_the_replay) {
    cstring_t del[] = { "scorescreen_replay_delete", SVR_OLD };
    cstring_t yes[] = { "scorescreen_replay_delete", SVR_OLD, "yes" };
    svr_begin(true, true);
    svr_command(2, del);
    T_EQ(svr_asks, 1u);
    T_STREQ(svr_ask, "Fixture delete replay '" SVR_OLD "'?");
    T_STREQ(svr_read(SVR_OLD), "an older game");
    svr_command(3, yes);
    T_STREQ(svr_read(SVR_OLD), "");
    T_EQ(svr_opens, 1u);
    T_ASSERT(strstr(svr_rows, SVR_OLD) == NULL);
    T_ASSERT(strstr(svr_rows, SVR_LAST) != NULL);
    T_STREQ(svr_name, "");
    svr_end();
}

/* A name that would leave the replays folder, or none: nothing is written, asked or closed. */
TEST(wc3_score_replay, a_name_that_is_not_a_replay_is_refused) {
    cstring_t away[] = { "scorescreen_replay_save", "../Away" }, empty[] = { "scorescreen_replay_save", "  " };
    cstring_t del[] = { "scorescreen_replay_delete", "" };
    svr_begin(true, true);
    svr_command(2, away);
    svr_command(2, empty);
    svr_command(2, del);
    T_EQ(svr_asks + svr_closes + svr_opens, 0u);
    svr_end();
}
#endif
