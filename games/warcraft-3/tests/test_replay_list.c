/* test_replay_list.c — FS_ListUserFiles (common/common.c), which lists the replays folder for the View Replay screen
 * as FS_ListSaves lists the saves: base names without the extension, newest first, other files left out, nothing
 * for a folder that does not exist. */
#include <stdio.h>
#include <string.h>
#include <time.h>
#ifdef _WIN32
#include <sys/utime.h>
#define trl_utime(path, times) _utime(path, times)
typedef struct _utimbuf trlTimes_t;
#else
#include <utime.h>
#define trl_utime(path, times) utime(path, times)
typedef struct utimbuf trlTimes_t;
#endif

#include "common.h"
#include "test.h"

/* Write an empty file in the replays folder, last changed `age` seconds ago. */
static void trl_touch(cstring_t name, time_t age) {
    PATHSTR path;
    char rel[64];
    trlTimes_t times = { .actime = time(NULL) - age, .modtime = time(NULL) - age };
    snprintf(rel, sizeof(rel), "replays/%s", name);
    FS_UserPath(rel, path, sizeof(path));
    FILE *file = fopen(path, "wb");
    T_NOT_NULL(file);
    if (file) fclose(file);
    T_EQ(trl_utime(path, &times), 0);
}

TEST(replay_list, lists_replays_newest_first_without_other_files) {
    PATHSTR dir;
    char list[256] = { 0 };
    cstring_t second;
    FS_SetHomeDirectory(Test_TempPath("replay-list-test"));
    T_EQ(FS_ListUserFiles("replays", ".owr", list, sizeof(list)), 0); /* no folder yet */
    FS_UserPath("replays", dir, sizeof(dir));
    T_ASSERT(FS_CreateDirectoryPath(dir));
    trl_touch("Old Game.owr", 30);
    trl_touch("2026-12-12 21.30.00 (2)Rivercross.owr", 10);
    trl_touch("notes.txt", 5);
    T_EQ(FS_ListUserFiles("replays", ".owr", list, sizeof(list)), 2);
    T_STREQ(list, "2026-12-12 21.30.00 (2)Rivercross");
    second = list + strlen(list) + 1;
    T_STREQ(second, "Old Game");
    T_EQ(second[strlen(second) + 1], '\0');
}
