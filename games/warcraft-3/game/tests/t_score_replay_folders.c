#ifdef BZ_TESTS
#include "shared/test.h"
#include "../g_local.h"
#include "../hud/hud_local.h"

void Test_ReplayPanelBegin(void);
void Test_ReplayPanelEnd(void);
cstring_t Test_ReplayRows(void);
extern __typeof__(gi.StoragePath) test_server_storage_path;

static void Browse(cstring_t dir) {
    cstring_t args[] = { "scorescreen_replay", dir };
    G_ClientCommand(g_edicts, dir ? 2 : 1, args);
}

/* Use the private home that the server prepared, so directory tests also exercise the real storage boundary. */
static void MakeFolder(PATHSTR dir) {
    T_ASSERT(test_server_storage_path(GAME_STORAGE_REPLAY, GAME_STORAGE_READ, "LastReplay", dir, MAX_PATHLEN));
    strcpy(strrchr(dir, '/') + 1, "Autosaved");
    T_EQ(Test_FreshDir(dir), 0);
}

TEST(wc3_score_replay, folders_show_icons_and_save_only_in_the_viewed_directory) {
    PATHSTR path, dir;
    cstring_t save[] = { "scorescreen_replay_save", "Copy" };
    Test_ReplayPanelBegin();
    MakeFolder(dir);
    Browse(NULL);
    T_NOT_NULL(strstr(Test_ReplayRows(), "> Autosaved\tAutosaved/"));
    T_NOT_NULL(strstr(Test_ReplayRows(), "> LastReplay\tLastReplay"));
    Browse("Autosaved/");
    T_ASSERT(hud.replay_list.ListBox.SelectFirst);
    T_STREQ(hud.replay_list.ListBox.FetchCommand, "scorescreen_replay");
    T_ASSERT(hud.replay_list.Font.LabelFlags & UILABEL_ICONS);
    T_NOT_NULL(strstr(Test_ReplayRows(), "(up one level)\t../"));
    T_NULL(strstr(Test_ReplayRows(), "LastReplay"));
    Browse("../");
    T_ASSERT(!hud.replay_list.ListBox.SelectFirst);
    T_NOT_NULL(strstr(Test_ReplayRows(), "LastReplay"));
    Browse("Autosaved/");
    Browse("../../");
    G_ClientCommand(g_edicts, 2, save);
    T_ASSERT(test_server_storage_path(GAME_STORAGE_REPLAY, GAME_STORAGE_READ, "Autosaved/Copy", path, sizeof(path)));
    FILE *file = fopen(path, "rb");
    T_NOT_NULL(file);
    if (file) {
        char data[32] = { 0 };
        T_EQ(fread(data, 1, sizeof(data), file), strlen("this game"));
        T_STREQ(data, "this game");
        fclose(file);
    }
    T_ASSERT(!test_server_storage_path(GAME_STORAGE_REPLAY, GAME_STORAGE_READ, "Autosaved/../Copy", path, sizeof(path)));
    Test_RemoveTree(dir);
    Test_ReplayPanelEnd();
}

TEST(wc3_score_replay, deleting_in_a_folder_leaves_the_same_root_name_alone) {
    PATHSTR path, dir;
    cstring_t del[] = { "scorescreen_replay_delete", "older", "yes" };
    Test_ReplayPanelBegin();
    MakeFolder(dir);
    T_ASSERT(test_server_storage_path(GAME_STORAGE_REPLAY, GAME_STORAGE_WRITE, "Autosaved/Older", path, sizeof(path)));
    FILE *file = fopen(path, "wb");
    T_NOT_NULL(file);
    if (file) fclose(file);
    Browse("Autosaved/");
    T_NOT_NULL(strstr(Test_ReplayRows(), "Older"));
    G_ClientCommand(g_edicts, 3, del);
    T_NULL(strstr(Test_ReplayRows(), "Older"));
    T_NOT_NULL(strstr(Test_ReplayRows(), "(up one level)"));
    Browse(NULL);
    T_NOT_NULL(strstr(Test_ReplayRows(), "Older"));
    Test_RemoveTree(dir);
    Test_ReplayPanelEnd();
}
#endif
