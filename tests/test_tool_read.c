/* TEST_CFLAGS leave the tools' archive helpers out; test-core links no archive code, so they (and the
 * common/mpq.c tool_common.h includes) build here. */
#undef TOOL_COMMON_NO_MPQ
#include "tools/tool_common.h"
#include "shared/test.h"
#include <stdio.h>
#include <stdlib.h>
#include <unistd.h>

#define TOOL_READ_PATH_SIZE 512 // bytes; Test_TempPath's own limit (TEST_TEMP_PATH_SIZE in shared/test.c)

/* maptool read UI\WorldEditStrings.txt into a buffer of exactly the file's size and handed it to the INI parser,
 * whose strlen ran past the end (#1463, AddressSanitizer). Tool_ReadArchiveFile's buffer ends in a NUL after the
 * file's last byte, so a text table measures as its own size. */
TEST(tool_read, archive_text_file_ends_in_nul) {
    static char const text[] = "[WorldEditStrings]\r\nWESTRING_PLAYER=Player\r\n";
    char path[TOOL_READ_PATH_SIZE];
    handle_t archives[2] = { 0 };
    void *buf = NULL;
    snprintf(path, sizeof(path), "%s", Test_TempPath("tool-read-XXXXXX"));
    int fd = mkstemp(path);
    T_ASSERT(fd >= 0); close(fd);
    T_ASSERT(SFileCreateArchive(path, 0, 16, &archives[1]));
    T_ASSERT(SFileAddFileFromBuffer(archives[1], "UI\\WorldEditStrings.txt", text, sizeof(text) - 1)); /* no NUL */
    T_ASSERT(SFileCloseArchive(archives[1]));
    T_ASSERT(SFileOpenArchive(path, 0, 0, &archives[1]));
    int const size = Tool_ReadArchiveFile(archives, 2, "UI\\WorldEditStrings.txt", &buf);
    T_EQ(size, (int)sizeof(text) - 1);
    T_NOT_NULL(buf);
    T_EQ(((char const *)buf)[size], '\0');
    T_EQ(strlen(buf), sizeof(text) - 1);
    T_EQ(memcmp(buf, text, sizeof(text) - 1), 0);
    free(buf), buf = NULL;
    T_EQ(Tool_ReadArchiveFile(archives, 2, "UI\\Missing.txt", &buf), -1);
    T_NULL(buf);
    Tool_CloseArchives(archives, 2);
    unlink(path);
}
