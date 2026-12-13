/* test_replay_folders.c — FS_ListUserFiles (common/common.c) lists a folder's subfolders before its files, as 1.29.2's
 * View Replay lists its Autosaved folder first: each folder with a trailing '/', by name, hidden ones left out, then
 * the replays newest first as test_replay_list.c checks. */
#include <stdio.h>
#include <string.h>

#include "common.h"
#include "test.h"

/* A folder below the test's home. */
static void trf_folder(cstring_t rel) {
    PATHSTR path;
    FS_UserPath(rel, path, sizeof(path));
    T_ASSERT(FS_CreateDirectoryPath(path));
}

TEST(replay_list, lists_folders_first_by_name) {
    PATHSTR path;
    char list[256] = { 0 };
    cstring_t name = list;
    FILE *file;
    FS_SetHomeDirectory(Test_TempPath("replay-folders-test"));
    trf_folder("replays/Mine");
    trf_folder("replays/Autosaved/Custom");
    trf_folder("replays/.hidden");
    FS_UserPath("replays/LastReplay.owr", path, sizeof(path));
    T_NOT_NULL(file = fopen(path, "wb"));
    if (file) fclose(file);
    T_EQ(FS_ListUserFiles("replays", ".owr", list, sizeof(list)), 3);
    T_STREQ(name, "Autosaved/");
    T_STREQ(name += strlen(name) + 1, "Mine/");
    T_STREQ(name += strlen(name) + 1, "LastReplay");
    T_EQ(FS_ListUserFiles("replays/Autosaved", ".owr", list, sizeof(list)), 1);
    T_STREQ(list, "Custom/");
    T_EQ(FS_ListUserFiles("replays/Autosaved/Custom", ".owr", list, sizeof(list)), 0);
}
