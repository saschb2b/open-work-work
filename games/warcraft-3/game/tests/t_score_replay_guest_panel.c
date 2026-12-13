#ifdef BZ_TESTS
/* A remote viewer can only ask for the local chooser and its questions. Nothing it sends edits host storage. */
#include "shared/test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"
#include "../hud/score_screen_table.h"

void Test_ReplayGuestBegin(void);
void Test_ReplayPanelEnd(void);
cstring_t Test_ReplayRows(void);
extern __typeof__(gi.StoragePath) test_server_storage_path;

TEST(wc3_score_replay_guests, receipt_opens_a_private_chooser_and_never_grants_host_access) {
    PATHSTR path;
    cstring_t open[] = { "scorescreen_replay" };
    cstring_t del[] = { "scorescreen_replay_delete", "Older", "yes" };
    cstring_t save[] = { "scorescreen_replay_save", "Older", "yes" };
    cstring_t saved[] = { "scorescreen_replay", "saved" };
    Test_ReplayGuestBegin();
    wc3ScoreView_t *view = G_ScoreViewer(g_edicts, NULL);
    T_NOT_NULL(view);
    globals.ClientStorageReady(g_edicts, GAME_STORAGE_MULTIPLAYER_SAVE);
    T_EQ(view->replay, WC3_SCORE_REPLAY_WAITING);
    globals.ClientStorageReady(g_edicts, GAME_STORAGE_REPLAY);
    T_EQ(view->replay, WC3_SCORE_REPLAY_GUEST);
    G_ClientCommand(g_edicts, 1, open);
    T_NULL(strstr(Test_ReplayRows(), "Older"));
    T_NOT_NULL(strstr(Test_ReplayRows(), "(up one level)"));
    T_ASSERT(hud.replay_panel.SaveReplaySaveButton && !strstr(hud.replay_panel.SaveReplaySaveButton->OnClick, "{"));
    G_ClientCommand(g_edicts, 3, del);
    G_ClientCommand(g_edicts, 3, save);
    T_ASSERT(test_server_storage_path(GAME_STORAGE_REPLAY, GAME_STORAGE_READ, "Older", path, sizeof(path)));
    FILE *file = fopen(path, "rb");
    T_NOT_NULL(file);
    if (file) {
        char data[32] = { 0 };
        T_EQ(fread(data, 1, sizeof(data), file), strlen("an older game"));
        T_STREQ(data, "an older game");
        fclose(file);
    }
    G_ClientCommand(g_edicts, 2, saved);
    T_EQ(view->replay, WC3_SCORE_REPLAY_SAVED);
    Test_ReplayPanelEnd();
}
#endif
