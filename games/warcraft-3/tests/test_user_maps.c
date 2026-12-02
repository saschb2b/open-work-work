#include <stdio.h>
#include <string.h>
#include <zlib.h>
#include "common.h"
#include "test.h"

void test_commands_setup(void);

static bool file_has(cstring_t path, void const *bytes, size_t size) {
    char got[16] = { 0 };
    FILE *f = fopen(path, "rb");
    size_t n = f ? fread(got, 1, sizeof(got), f) : 0;
    if (f) fclose(f);
    return f && n == size && !memcmp(got, bytes, size);
}

static bool file_exists(cstring_t path) {
    FILE *f = fopen(path, "rb");
    if (f) fclose(f);
    return f != NULL;
}

/* LAN map transfer: a joiner stores the host's map only under its own Maps folder, by the host's relative path. */
TEST(user_maps, paths_reject_escapes) {
    T_ASSERT(FS_UserMapPathValid("Maps\\Download\\Footmen Frenzy (v1.7).w3x"));
    T_ASSERT(FS_UserMapPathValid("Maps/(2)BootyBay.w3m"));
    T_ASSERT(!FS_UserMapPathValid("Maps\\..\\..\\.bashrc.w3m"));
    T_ASSERT(!FS_UserMapPathValid("Scripts\\Blizzard.w3m"));
    T_ASSERT(!FS_UserMapPathValid("Maps\\notes.txt"));
    T_ASSERT(!FS_UserMapPathValid("Maps\\C:evil.w3m"));
    T_ASSERT(!FS_UserMapPathValid("/etc/evil.w3m"));
    T_ASSERT(!FS_UserMapPathValid(NULL));
}

/* A received map is written piece by piece to its .part file and appears under its name only once it is kept; a
 * dropped transfer leaves nothing, and the copy stored before stays. */
TEST(user_maps, received_maps_land_in_the_user_maps_folder) {
    char home[MAX_PATHLEN], path[MAX_PATHLEN + 32], part[MAX_PATHLEN + 40];
    FILE *out;

    snprintf(home, sizeof(home), "%s", Test_TempPath("user-maps-home"));
    FS_SetHomeDirectory(home);
    snprintf(path, sizeof(path), "%s/Maps/Download/Fixture.w3m", home);
    snprintf(part, sizeof(part), "%s.part", path);
    T_NOT_NULL(out = FS_CreateUserMap("Maps\\Download\\Fixture.w3m"));
    if (!out) return;
    T_EQ(fwrite("MPQ\x1a", 1, 4, out), 4);
    T_EQ(fwrite("ok", 1, 2, out), 2);
    T_ASSERT(!file_exists(path));
    T_ASSERT(FS_CloseUserMap("Maps\\Download\\Fixture.w3m", out, true));
    T_ASSERT(file_has(path, "MPQ\x1aok", 6));
    T_ASSERT(!file_exists(part));

    T_NOT_NULL(out = FS_CreateUserMap("Maps\\Download\\Fixture.w3m"));
    if (out) {
        T_EQ(fwrite("broken", 1, 6, out), 6);
        T_ASSERT(!FS_CloseUserMap("Maps\\Download\\Fixture.w3m", out, false));
    }
    T_ASSERT(!file_exists(part));
    T_ASSERT(file_has(path, "MPQ\x1aok", 6));
    T_ASSERT(FS_CreateUserMap("Maps\\..\\escape.w3m") == NULL);
}

/* The LAN host reads its map in pieces and takes its CRC without holding it whole: a received map in the user
 * folder (a loose file), and an archive member of the same name, which wins as it does for FS_ReadFile. */
TEST(user_maps, streams_read_maps_in_pieces_in_read_file_order) {
    static uint8_t loose[200000], member[150000];
    cstring_t const name = "Maps\\Stream\\Piece.w3x";
    char home[MAX_PATHLEN], old_home[MAX_PATHLEN], mpq[MAX_PATHLEN + 32];
    uint8_t piece[100];
    uint32_t crc = 0, size = 0;
    handle_t archive = NULL, mounted;
    fsStream_t s;
    FILE *out;

    test_commands_setup();
    FOR_LOOP(i, sizeof(loose)) loose[i] = (uint8_t)((i * 2654435761u) >> 24);
    FOR_LOOP(i, sizeof(member)) member[i] = (uint8_t)(i % 251);
    snprintf(old_home, sizeof(old_home), "%s", FS_HomePath());
    snprintf(home, sizeof(home), "%s", Test_TempPath("stream-home"));
    FS_SetHomeDirectory(home);
    T_NOT_NULL(out = FS_CreateUserMap(name));
    if (!out) return;
    T_EQ(fwrite(loose, 1, sizeof(loose), out), sizeof(loose));
    T_ASSERT(FS_CloseUserMap(name, out, true));
    FS_AddUserMapsDirectory();

    T_ASSERT(FS_OpenStream(name, &s));
    T_ASSERT(s.disk != NULL && s.member == NULL);
    T_EQ(s.size, (uint32_t)sizeof(loose));
    T_ASSERT(FS_ReadStream(&s, 123457, piece, sizeof(piece)));
    T_ASSERT(!memcmp(piece, loose + 123457, sizeof(piece)));
    T_ASSERT(FS_ReadStream(&s, s.size - 1, piece, 1));
    T_ASSERT(!FS_ReadStream(&s, s.size - 1, piece, 2)); /* past the end */
    T_ASSERT(FS_CrcStream(&s, &crc));
    T_EQ(crc, (uint32_t)crc32(0, loose, sizeof(loose)));
    FS_CloseStream(&s);
    T_ASSERT(s.disk == NULL);

    snprintf(mpq, sizeof(mpq), "%s", Test_TempPath("stream-members.mpq"));
    T_ASSERT(SFileCreateArchive(mpq, 0, 8, &archive));
    if (!archive) return;
    T_ASSERT(SFileAddFileFromBuffer(archive, name, member, sizeof(member)));
    T_ASSERT(SFileCloseArchive(archive));
    T_NOT_NULL(mounted = FS_AddArchive(mpq));
    T_ASSERT(FS_OpenStream(name, &s));
    T_ASSERT(s.member != NULL && s.disk == NULL);
    T_EQ(s.size, (uint32_t)sizeof(member));
    T_ASSERT(FS_ReadStream(&s, 70001, piece, sizeof(piece)));
    T_ASSERT(!memcmp(piece, member + 70001, sizeof(piece)));
    T_ASSERT(FS_ReadStream(&s, 5, piece, sizeof(piece))); /* backwards too */
    T_ASSERT(!memcmp(piece, member + 5, sizeof(piece)));
    T_ASSERT(FS_CrcStream(&s, &crc));
    T_EQ(crc, (uint32_t)crc32(0, member, sizeof(member)));
    FS_CloseStream(&s);
    uint8_t *whole = FS_ReadFile(name, &size);
    T_ASSERT(whole && size == sizeof(member) && !memcmp(whole, member, sizeof(member)));
    FS_FreeFile(whole);

    if (mounted) FS_RemoveArchive(mounted);
    T_ASSERT(!FS_OpenStream("Maps\\Stream\\Absent.w3x", &s));
    snprintf(mpq, sizeof(mpq), "%s/Maps/Stream/Piece.w3x", home);
    remove(mpq); /* later suites list the maps of every game folder */
    FS_SetHomeDirectory(old_home);
}
