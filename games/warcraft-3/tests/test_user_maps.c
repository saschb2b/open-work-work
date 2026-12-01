#include <stdio.h>
#include <string.h>
#include "common.h"
#include "test.h"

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

TEST(user_maps, received_maps_land_in_the_user_maps_folder) {
    char home[MAX_PATHLEN], path[MAX_PATHLEN + 32], part[MAX_PATHLEN + 40];
    char bytes[8] = { 0 };
    FILE *f;

    snprintf(home, sizeof(home), "%s", Test_TempPath("user-maps-home"));
    FS_SetHomeDirectory(home);
    T_ASSERT(FS_WriteUserMap("Maps\\Download\\Fixture.w3m", "MPQ\x1aok", 6));
    snprintf(path, sizeof(path), "%s/Maps/Download/Fixture.w3m", home);
    snprintf(part, sizeof(part), "%s.part", path);
    f = fopen(path, "rb");
    T_ASSERT(f != NULL);
    if (f) {
        T_EQ(fread(bytes, 1, sizeof(bytes), f), 6);
        fclose(f);
    }
    T_ASSERT(!memcmp(bytes, "MPQ\x1aok", 6));
    T_ASSERT(fopen(part, "rb") == NULL);
    T_ASSERT(!FS_WriteUserMap("Maps\\..\\escape.w3m", "x", 1));
}
