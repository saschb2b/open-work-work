#include "common/common.h"
#include "common/online.h"
#include "shared/test.h"
#include <sys/stat.h>
#include <zlib.h>
#ifdef _WIN32
#include <direct.h>
#define om_mkdir(path) _mkdir(path) /* MinGW's mkdir takes no mode */
#else
#define om_mkdir(path) mkdir(path, 0755)
#endif

void test_client_stubs_set_fs_root(cstring_t root);

/* The Internet join check (Online_Join): a guest without the lobby map joins and downloads it from the host, a guest
 * whose installed copy differs is refused, and a path the map transfer would not store is refused before joining.
 * The join used to refuse every guest that lacked the map ("The game map is not installed."). */
TEST(online_map, a_guest_downloads_a_missing_map_and_refuses_a_different_copy) {
    static uint8_t const bytes[] = "a map's bytes";
    PATHSTR root;
    char dir[MAX_PATHLEN + 32];
    uint32_t crc = (uint32_t)crc32(0, bytes, sizeof(bytes)), got = 0;
    FILE *f;

    snprintf(root, sizeof(root), "%s", Test_TempPath("online-map"));
    om_mkdir(root);
    snprintf(dir, sizeof(dir), "%s/Maps", root), om_mkdir(dir);
    snprintf(dir, sizeof(dir), "%s/Maps/Download", root), om_mkdir(dir);
    snprintf(dir, sizeof(dir), "%s/Maps/Download/Here.w3x", root);
    T_NOT_NULL(f = fopen(dir, "wb"));
    if (!f) return;
    T_EQ(fwrite(bytes, 1, sizeof(bytes), f), sizeof(bytes));
    fclose(f);
    test_client_stubs_set_fs_root(root);
    T_ASSERT(Online_MapCrc("Maps\\Download\\Here.w3x", &got));
    T_EQ(got, crc);
    T_EQ(Online_CheckMap("Maps\\Download\\Here.w3x", crc), ONLINE_MAP_SAME);
    T_EQ(Online_CheckMap("Maps\\Download\\Here.w3x", crc ^ 1), ONLINE_MAP_DIFFERENT);
    T_ASSERT(!Online_MapCrc("Maps\\Download\\Gone.w3x", &got));
    T_EQ(Online_CheckMap("Maps\\Download\\Gone.w3x", crc), ONLINE_MAP_MISSING);
    T_EQ(Online_CheckMap("Maps\\..\\Gone.w3x", crc), ONLINE_MAP_UNSAFE);
    T_EQ(Online_CheckMap("Scripts\\Gone.w3x", crc), ONLINE_MAP_UNSAFE);
    test_client_stubs_set_fs_root(NULL);
    remove(dir);
}
