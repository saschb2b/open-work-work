/* test_client_replay_folders.c — the replays folder's own folders in the client (client/cl_replay.c), which the View
 * Replay screen opens as 1.29.2 opens Replay\Autosaved: the menu lists a folder by its name in the replays folder,
 * and reads and plays a replay in it by that name; a name that leaves the replays folder is refused. Uses
 * test_client_replay.c's FS stubs and replay writer. */
#include <string.h>
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>
#define tcf_mkdir(dir) _mkdir(dir)
#else
#define tcf_mkdir(dir) mkdir(dir, 0755)
#endif

#include "test.h"
#include "../../../client/client.h"
#include "../../../client/cl_replay.h"

extern char tcr_listed[64]; /* test_client_replay.c: what the client asked FS_ListUserFiles for */
cstring_t tcr_write(void);

TEST(replay_playback, the_menu_lists_a_folder_of_the_replays) {
    char list[64];
    T_EQ(CL_ReplayList("Autosaved/Custom", list, sizeof(list)), 1u);
    T_STREQ(tcr_listed, BZ_REPLAY_DIR "/Autosaved/Custom *" BZ_REPLAY_EXTENSION);
    tcr_listed[0] = '\0';
    T_EQ(CL_ReplayList("../saves", list, sizeof(list)), 0u);
    T_EQ(CL_ReplayList("/home", list, sizeof(list)), 0u);
    T_STREQ(tcr_listed, ""); /* neither was listed */
    T_STREQ(list, "");
}

/* A replay in <home>/replays/Autosaved/Custom: its header and its playback by "Autosaved/Custom/<name>". */
TEST(replay_playback, the_menu_reads_and_plays_a_replay_in_a_folder) {
    cstring_t const levels[] = { "", BZ_REPLAY_DIR, BZ_REPLAY_DIR "/Autosaved", BZ_REPLAY_DIR "/Autosaved/Custom" };
    PATHSTR dir;
    char path[MAX_PATHLEN + 32];
    replayHeader_t hdr;
    FILE *in, *out;
    FOR_LOOP(i, sizeof(levels) / sizeof(*levels)) FS_UserPath(levels[i], dir, sizeof(dir)), tcf_mkdir(dir);
    snprintf(path, sizeof(path), "%s/Replay_2026_12_13_0901%s", dir, BZ_REPLAY_EXTENSION);
    in = fopen(tcr_write(), "rb"), out = fopen(path, "wb");
    T_ASSERT(in && out);
    for (int c; in && out && (c = fgetc(in)) != EOF;) fputc(c, out);
    if (in) fclose(in);
    if (out) fclose(out);
    T_ASSERT(CL_ReplayReadHeader("Autosaved/Custom/Replay_2026_12_13_0901", &hdr));
    T_EQ(hdr.num_perspectives, 2u);
    T_ASSERT(!CL_ReplayReadHeader("Autosaved/../../Autosaved/Custom/Replay_2026_12_13_0901", &hdr));
    T_ASSERT(!CL_ReplayReadHeader("Autosaved\\Custom\\Replay_2026_12_13_0901", &hdr));
    CL_ReplayStop();
    cls.state = ca_disconnected;
    T_ASSERT(CL_ReplayStart("Autosaved/Custom/Replay_2026_12_13_0901"));
    T_ASSERT(CL_ReplayActive());
    CL_ReplayStop();
    cls.state = ca_disconnected;
    remove(path);
}
