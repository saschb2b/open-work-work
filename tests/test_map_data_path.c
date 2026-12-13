#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "common.h"
#include "test.h"

/* A map's script writes files (PreloadGenEnd) below the user folder's CustomMapData, subfolders created, as Warcraft
 * III writes them below Documents\Warcraft III\CustomMapData; a name that would leave the folder is refused. */
TEST(map_data_path, resolves_below_custom_map_data_and_creates_subfolders) {
    char path[MAX_PATHLEN], want[MAX_PATHLEN + 64];
    struct stat st;
    T_ASSERT(FS_HomePath()[0] != '\0');
    T_ASSERT(FS_MapDataPath("trace.txt", path, sizeof(path)));
    snprintf(want, sizeof(want), "%s/CustomMapData/trace.txt", FS_HomePath());
    T_STREQ(path, want);
    T_ASSERT(FS_MapDataPath("Save\\Hero Siege\\code.txt", path, sizeof(path)));
    snprintf(want, sizeof(want), "%s/CustomMapData/Save/Hero Siege/code.txt", FS_HomePath());
    T_STREQ(path, want);
    snprintf(want, sizeof(want), "%s/CustomMapData/Save/Hero Siege", FS_HomePath());
    T_ASSERT(stat(want, &st) == 0 && S_ISDIR(st.st_mode));
}

TEST(map_data_path, refuses_names_that_leave_the_folder) {
    char path[MAX_PATHLEN];
    T_ASSERT(!FS_MapDataPath("", path, sizeof(path)));
    T_ASSERT(!FS_MapDataPath(NULL, path, sizeof(path)));
    T_ASSERT(!FS_MapDataPath("..\\config.cfg", path, sizeof(path)));
    T_ASSERT(!FS_MapDataPath("Save/../../config.cfg", path, sizeof(path)));
    T_ASSERT(!FS_MapDataPath("/etc/passwd", path, sizeof(path)));
    T_ASSERT(!FS_MapDataPath("\\Windows\\win.ini", path, sizeof(path)));
    T_ASSERT(!FS_MapDataPath("C:\\evil.txt", path, sizeof(path)));
    T_ASSERT(!FS_MapDataPath("bad\nname.txt", path, sizeof(path)));
}
