/* A stale download may be a link to a named replay. Opening LastReplay's staging file must leave it intact. */
#ifndef _WIN32
#include <unistd.h>
#include "common.h"
#include "test.h"

TEST(replay_list, an_incoming_recording_cannot_write_through_a_staging_link) {
    PATHSTR target, path, part;
    FS_SetHomeDirectory(Test_TempPath("replay-transfer-test"));
    FS_ReplayPath("Private", true, target, sizeof(target));
    FILE *file = fopen(target, "wb");
    T_NOT_NULL(file);
    if (file) fputs("old", file), fclose(file);
    FS_ReplayPath("LastReplay", true, path, sizeof(path));
    T_ASSERT(snprintf(part, sizeof(part), "%s.part", path) < (int)sizeof(part));
    T_EQ(symlink("Private.owr", part), 0);
    file = FS_CreatePartFile(path);
    if (file) FS_ClosePartFile(path, file, false);
    T_NOT_NULL(file = fopen(target, "rb"));
    if (file) {
        T_EQ(fgetc(file), 'o');
        fclose(file);
    }
    unlink(part);
}
#endif
