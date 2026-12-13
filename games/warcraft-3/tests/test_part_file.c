#include "common.h"
#include "test.h"

/* A retry must replace a stale partial file, even on CRTs without the C11 exclusive fopen mode.
 * The stream carries binary data, including bytes that Windows text mode would translate. */
TEST(user_maps, retry_writes_a_fresh_binary_part_file) {
    char const data[] = "\n\x1a\r";
    cstring_t path = Test_TempPath("retry.w3m");
    PATHSTR part;
    T_ASSERT(snprintf(part, sizeof(part), "%s.part", path) < (int)sizeof(part));
    FILE *file = fopen(part, "wb");
    T_NOT_NULL(file);
    if (!file) return;
    fputs("stale transfer", file);
    T_EQ(fclose(file), 0);

    file = FS_CreatePartFile(path);
    T_NOT_NULL(file);
    if (!file) return;
    T_EQ(fwrite(data, 1, sizeof(data), file), sizeof(data));
    T_ASSERT(FS_ClosePartFile(path, file, true));
    file = fopen(path, "rb");
    T_NOT_NULL(file);
    if (!file) return;
    FOR_LOOP(i, sizeof(data)) T_EQ(fgetc(file), data[i]);
    T_EQ(fgetc(file), EOF);
    fclose(file);
    remove(path);
}
