/*
 * test_utf8_map_paths.c — regression tests for Chinese / non-ASCII map filenames (issue #3574).
 */
#include <stdio.h>
#include <string.h>
#include "common.h"
#include "mpq.h"
#include "test.h"

typedef struct {
    bool found;
    char name[MAX_PATHLEN];
    char path[MAX_PATHLEN * 2];
} utf8Scan_t;

static void utf8_scan_entry(cstring_t name, cstring_t path, bool is_dir, bool is_file, void *user) {
    utf8Scan_t *scan = user;
    if (is_dir || !is_file || strcmp(name, scan->name) != 0) return;
    scan->found = true;
    snprintf(scan->path, sizeof(scan->path), "%s", path);
}

/* Maps with Chinese filenames and subfolders must pass validation, disk enumeration, MPQ open, and user-map import. */
TEST(utf8_map_paths, enumerates_opens_and_imports_chinese_map_filenames) {
    cstring_t const rel = "Maps\\真三\\真三国无双3.9d_AI0.792_wonder.w3x";
    cstring_t const fname = "真三国无双3.9d_AI0.792_wonder.w3x";
    char home[MAX_PATHLEN], dir[MAX_PATHLEN + 64], map_path[MAX_PATHLEN + 128];
    char imported[MAX_PATHLEN];
    uint8_t header[512] = { 'H', 'M', '3', 'W' };
    handle_t archive = NULL, member = NULL;

    T_ASSERT(FS_UserMapPathValid(rel));

    snprintf(home, sizeof(home), "%s", Test_TempPath("utf8-map-paths"));
    FS_SetHomeDirectory(home);
    snprintf(dir, sizeof(dir), "%s/Maps/真三", home);
    T_ASSERT(FS_CreateDirectoryPath(dir));
    snprintf(map_path, sizeof(map_path), "%s/%s", dir, fname);

    T_ASSERT(SFileCreateArchiveWithPrefix(map_path, header, sizeof(header), 16, &archive));
    if (!archive) return;
    T_ASSERT(SFileAddFileFromBuffer(archive, "war3map.wts", "ok", 2));
    SFileCloseArchive(archive);
    archive = NULL;

    utf8Scan_t scan = { 0 };
    snprintf(scan.name, sizeof(scan.name), "%s", fname);
    T_ASSERT(FS_ForEachDiskEntry(dir, utf8_scan_entry, &scan));
    T_ASSERT(scan.found);
    T_ASSERT(FS_IsMapHeader(scan.path));

    T_ASSERT(SFileOpenArchive(scan.path, 0, 0, &archive));
    if (archive) {
        char buf[8] = { 0 };
        uint32_t read = 0;
        T_ASSERT(SFileOpenFileEx(archive, "war3map.wts", SFILE_OPEN_FROM_MPQ, &member));
        if (member) {
            T_ASSERT(SFileReadFile(member, buf, 2, &read, NULL));
            T_EQ(read, 2u);
            T_STREQ(buf, "ok");
            SFileCloseFile(member);
        }
        SFileCloseArchive(archive);
    }

    /* Importing the same Chinese-named map from outside the home folder must preserve its UTF-8 filename. */
    char ext_dir[MAX_PATHLEN + 64], ext_path[MAX_PATHLEN + 128];
    snprintf(ext_dir, sizeof(ext_dir), "%s", Test_TempPath("utf8-map-import-src"));
    T_ASSERT(FS_CreateDirectoryPath(ext_dir));
    snprintf(ext_path, sizeof(ext_path), "%s/%s", ext_dir, fname);
    T_ASSERT(SFileCreateArchiveWithPrefix(ext_path, header, sizeof(header), 16, &archive));
    if (archive) {
        T_ASSERT(SFileAddFileFromBuffer(archive, "war3map.wts", "ok", 2));
        SFileCloseArchive(archive);
    }
    T_ASSERT(FS_ImportUserMap(ext_path, "Download", imported, sizeof(imported)));
    T_STREQ(imported, "Maps\\Download\\真三国无双3.9d_AI0.792_wonder.w3x");
}
