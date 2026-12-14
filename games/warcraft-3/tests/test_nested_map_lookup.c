/*
 * test_nested_map_lookup.c - the renderer asks a loose map for each asset by a nested path (Maps\X.w3x\<member>,
 * R_AssetCandidates' map scope). FS_OpenNestedLooseFile read the whole map file for every such lookup: 7 MB for each
 * model DotA 6.83c's creeps drew first, half a second in one frame (#1268). It now keeps the file's archive, keyed by
 * the file's time and size, until FS_SetMapContainer.
 */
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <utime.h>
#include "common.h"
#include "mpq.h"
#include "test.h"

void test_commands_setup(void);

static bool nml_write_map(cstring_t path, cstring_t text) {
    handle_t archive = NULL;
    if (!SFileCreateArchive(path, 0, 8, &archive) || !archive) return false;
    bool const ok = SFileAddFileFromBuffer(archive, "war3mapImported\\Note.txt", text, (uint32_t)strlen(text));
    return SFileCloseArchive(archive) && ok;
}

static bool nml_reads(cstring_t name, cstring_t want) {
    uint32_t size = 0;
    char *got = FS_ReadFile(name, &size);
    bool const ok = got && size == strlen(want) && !memcmp(got, want, size);
    if (got) FS_FreeFile(got);
    return ok;
}

TEST(nested_map_lookup, reads_members_of_a_loose_map_and_sees_it_rewritten) {
    cstring_t const member = "Maps\\Nest\\Scoped.w3x\\war3mapImported\\Note.txt";
    char home[MAX_PATHLEN], old_home[MAX_PATHLEN], path[MAX_PATHLEN + 32];
    struct stat st, now;
    uint32_t size = 0;
    FILE *out;

    test_commands_setup();
    snprintf(old_home, sizeof(old_home), "%s", FS_HomePath());
    snprintf(home, sizeof(home), "%s", Test_TempPath("nested-home"));
    FS_SetHomeDirectory(home);
    FS_AddUserMapsDirectory();
    T_NOT_NULL(out = FS_CreateUserMap("Maps\\Nest\\Scoped.w3x")); /* makes the folders; the archive replaces it */
    if (!out) return;
    T_ASSERT(FS_CloseUserMap("Maps\\Nest\\Scoped.w3x", out, true));
    snprintf(path, sizeof(path), "%s/Maps/Nest/Scoped.w3x", home);
    T_ASSERT(nml_write_map(path, "first"));

    T_ASSERT(nml_reads(member, "first"));
    T_ASSERT(nml_reads(member, "first")); /* the kept archive answers again */
    T_ASSERT(FS_ReadFile("Maps\\Nest\\Scoped.w3x\\war3mapImported\\Absent.txt", &size) == NULL);
    T_ASSERT(!FS_FileExists("Maps\\Nest\\Missing.w3x\\war3mapImported\\Note.txt"));

    /* A new download of the map has another size: its bytes are read, not the kept archive's. */
    T_ASSERT(nml_write_map(path, "second, longer"));
    T_ASSERT(nml_reads(member, "second, longer"));

    /* The same time and size is the kept file: its archive answers until FS_SetMapContainer frees it. */
    T_ASSERT(stat(path, &st) == 0);
    T_ASSERT(nml_write_map(path, "third, longer!"));
    struct utimbuf times = { st.st_atime, st.st_mtime }; /* not const: MinGW's utime takes a mutable one */
    T_ASSERT(utime(path, &times) == 0);
    T_ASSERT(stat(path, &now) == 0);
    T_EQ((int64_t)now.st_size, (int64_t)st.st_size);
    T_ASSERT(nml_reads(member, "second, longer"));
    FS_SetMapContainer(NULL);
    T_ASSERT(nml_reads(member, "third, longer!"));

    FS_SetMapContainer(NULL);
    remove(path); /* later suites list the maps of every game folder */
    FS_SetHomeDirectory(old_home);
}
