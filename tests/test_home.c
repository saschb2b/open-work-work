/*
 * test_home.c — No test reads or writes the player's own folder (CONTRIBUTING.md, "Where tests write").
 *
 * Linked into every test binary that carries the engine's filesystem: test_commands, test_openwarcraft3_ui and
 * openwarcraft3-tests. Before main runs, the platform's user-data root (APPDATA on Windows, XDG_DATA_HOME elsewhere)
 * names a folder inside this process's Test_TempPath directory, so common/main.c's own resolver and any program a test
 * starts resolve there, and the engine's home is that root's game folder. Before, openwarcraft3-tests used the
 * player's %APPDATA%\warcraft-3 or ~/.local/share/warcraft-3 (config.cfg, saves, Maps) and test_commands, which had no
 * home, wrote beside the source tree in share/warcraft-3.
 */
#include <stdlib.h>
#include "common/common.h"
#include "shared/test.h"

#ifdef _WIN32
#define TEST_USER_ROOT "APPDATA" /* the variable common/main.c builds the home from */
#define test_pathncmp _strnicmp
#else
#define TEST_USER_ROOT "XDG_DATA_HOME" /* an absolute value wins over ~/.local/share in common/main.c */
#define test_pathncmp strncmp
#endif

/* The player's own <root>/warcraft-3, which no test may touch; empty if none. Room for a whole root and the game. */
static char test_player_home[MAX_PATHLEN + sizeof("/" BZ_GAME)];

/* Runs before main and before every test: the home is private from the first file the engine opens. */
__attribute__((constructor)) static void Test_PrivateHome(void) {
    PATHSTR home;
    char const *root = Test_TempPath("user"), *was = getenv(TEST_USER_ROOT);
#ifndef _WIN32
    char const *user = getenv("HOME");
    if ((!was || was[0] != '/') && user && *user) snprintf(home, sizeof(home), "%s/.local/share", user), was = home;
    else if (!was || was[0] != '/') was = NULL;
#endif
    if (was && *was) snprintf(test_player_home, sizeof(test_player_home), "%s/%s", was, BZ_GAME);
    /* RECOMPLAUNCHER_DATA wins over the user root in common/main.c: a test started from a RecompLauncher shell would
     * hand a program it starts the player's game folder */
#ifdef _WIN32
    _putenv_s(TEST_USER_ROOT, root);
    _putenv_s("RECOMPLAUNCHER_DATA", "");
#else
    setenv(TEST_USER_ROOT, root, 1);
    unsetenv("RECOMPLAUNCHER_DATA");
#endif
    snprintf(home, sizeof(home), "%s/%s", root, BZ_GAME);
    FS_SetHomeDirectory(home);
    /* Windows deletes no open file: the archives tests mounted from the temp folder close first, so it goes at exit
     * (atexit runs this before Test_TempPath's own clean-up, which was registered above). */
    atexit(FS_Shutdown);
}

static bool Test_InTemp(cstring_t path) {
    cstring_t const temp = Test_TempPath("");
    return path && !test_pathncmp(path, temp, strlen(temp));
}

static bool Test_InPlayerHome(cstring_t path) {
    size_t const n = strlen(test_player_home);
    return n && path && !test_pathncmp(path, test_player_home, n) && (!path[n] || path[n] == '/' || path[n] == '\\');
}

/* Whichever home an earlier test swapped in, every per-user path is inside this process's temp folder, a program the
 * test starts would resolve the same, and no folder the engine reads maps or files from is the player's. */
TEST(test_home, tests_never_reach_the_players_folder) {
    PATHSTR dirs[32], path;
    uint32_t const n = FS_GameDirectories(dirs, sizeof(dirs) / sizeof(*dirs));
    T_ASSERT(Test_InTemp(FS_HomePath()));
    T_ASSERT(Test_InTemp(getenv(TEST_USER_ROOT)));
    FS_UserPath("config.cfg", path, sizeof(path));
    T_ASSERT(Test_InTemp(path) && !Test_InPlayerHome(path));
    FS_ConfigPath("autoexec.cfg", path, sizeof(path));
    T_ASSERT(Test_InTemp(path) && !Test_InPlayerHome(path));
    FS_SavePath("probe", path, sizeof(path));
    T_ASSERT(Test_InTemp(path) && !Test_InPlayerHome(path));
    FOR_LOOP(i, n) T_ASSERT(!Test_InPlayerHome(dirs[i]));
}

/* A folder an earlier process left under this one's name comes back empty, nested folders included. On Windows the
 * tree used to stay, and a run that got the same pid listed the stale maps and archives in it. */
TEST(test_home, fresh_folders_drop_what_an_earlier_process_left) {
    cstring_t const stale = "left-behind/Maps/Download/Stale.w3m";
    FILE *f;
    T_EQ(Test_FreshDir(Test_TempPath("left-behind")), 0);
    T_EQ(Test_FreshDir(Test_TempPath("left-behind/Maps")), 0);
    T_EQ(Test_FreshDir(Test_TempPath("left-behind/Maps/Download")), 0);
    T_NOT_NULL(f = fopen(Test_TempPath(stale), "wb"));
    if (f) fclose(f);
    T_EQ(Test_FreshDir(Test_TempPath("left-behind")), 0);
    T_NULL(f = fopen(Test_TempPath(stale), "rb"));
    if (f) fclose(f);
    T_NOT_NULL(f = fopen(Test_TempPath("left-behind/new.txt"), "wb"));
    if (f) fclose(f);
    Test_RemoveTree(Test_TempPath("left-behind"));
    T_NULL(f = fopen(Test_TempPath("left-behind/new.txt"), "rb"));
    if (f) fclose(f);
}
