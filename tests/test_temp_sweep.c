/*
 * test_temp_sweep.c — A test run's temp folder does not outlive the run (shared/test.c, Test_SweepStale).
 *
 * atexit removed each openwarcraft3-tests-<pid> folder, but a run that a signal, a crash, a timeout or a closing
 * sandbox ended never got there: one machine had 171 such folders in /tmp. Each run now holds its folder's .owner lock
 * and removes the folders of runs that have ended. These tests sweep a made-up root with one folder of each kind.
 */
#include <stdbool.h>
#include "shared/test.h"

#ifndef _WIN32
#include <fcntl.h>
#include <signal.h>
#include <stdio.h>
#include <string.h>
#include <sys/file.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <time.h>
#include <unistd.h>
#include <utime.h>

#define SWEEP_DEAD_PID 1073741823L // a pid above every pid_max (4194304 at most on Linux): no process has it
#define SWEEP_OLD_SECS (2 * 24 * 60 * 60) // seconds; older than shared/test.c's day for a lock-less folder
#define SWEEP_STARTS 2000 // folders made while another process sweeps
#define SWEEP_WAIT 100 // microseconds; a sweep that took a folder for a dead run's has removed it by then

/* root/name made with an .owner file when owner, and its mtime set back SWEEP_OLD_SECS when old. */
static const char *Sweep_Make(const char *root, const char *name, bool owner, bool old) {
    static char dir[640];
    char path[700];
    if (snprintf(dir, sizeof(dir), "%s/%s", root, name) >= (int)sizeof(dir)) return dir;
    Test_FreshDir(dir);
    if (owner) {
        FILE *f = snprintf(path, sizeof(path), "%s/.owner", dir) < (int)sizeof(path) ? fopen(path, "wb") : NULL;
        if (f) fclose(f);
    }
    if (old) {
        struct utimbuf t = { time(NULL) - SWEEP_OLD_SECS, time(NULL) - SWEEP_OLD_SECS };
        utime(dir, &t);
    }
    return dir;
}

static bool Sweep_Exists(const char *root, const char *name) {
    char dir[640];
    struct stat st;
    return snprintf(dir, sizeof(dir), "%s/%s", root, name) < (int)sizeof(dir) && stat(dir, &st) == 0;
}

/* A free owner lock is a dead run's, whatever its pid or age; a held one is a live run's, in any pid namespace. */
TEST(test_temp_sweep, owner_lock_decides) {
    char root[512], name[64], held[700];
    int fd;
    snprintf(root, sizeof(root), "%s", Test_TempPath("sweep-lock"));
    T_EQ(Test_FreshDir(root), 0);
    Sweep_Make(root, "openwarcraft3-tests-1073741823", true, false);
    snprintf(name, sizeof(name), "openwarcraft3-tests-%ld", (long)getppid());
    snprintf(held, sizeof(held), "%s/.owner", Sweep_Make(root, name, true, false));
    fd = open(held, O_RDWR);
    T_ASSERT(fd >= 0 && flock(fd, LOCK_EX | LOCK_NB) == 0); /* another open file: the sweep's probe conflicts */
    Test_SweepStale(root);
    T_ASSERT(!Sweep_Exists(root, "openwarcraft3-tests-1073741823"));
    T_ASSERT(Sweep_Exists(root, name));
    if (fd >= 0) close(fd);
    Test_SweepStale(root);
    T_ASSERT(!Sweep_Exists(root, name));
    Test_RemoveTree(root);
}

/* Without an owner file (a build before the lock), only a folder whose pid is gone and that is a day old goes. */
TEST(test_temp_sweep, lockless_folders_need_a_dead_pid_and_a_day) {
    char root[512], live[64];
    snprintf(root, sizeof(root), "%s", Test_TempPath("sweep-legacy"));
    T_EQ(Test_FreshDir(root), 0);
    snprintf(live, sizeof(live), "openwarcraft3-tests-%ld", (long)getppid());
    Sweep_Make(root, "openwarcraft3-tests-1073741823", false, true);
    Sweep_Make(root, "openwarcraft3-tests-1073741822", false, false);
    Sweep_Make(root, live, false, true);
    Sweep_Make(root, "openwarcraft3-tests-12x", false, true);
    Sweep_Make(root, "openwarcraft3-tests-", false, true);
    Sweep_Make(root, "unrelated-1073741823", false, true);
    Test_SweepStale(root);
    T_ASSERT(!Sweep_Exists(root, "openwarcraft3-tests-1073741823"));
    T_ASSERT(Sweep_Exists(root, "openwarcraft3-tests-1073741822")); /* young: maybe a sandboxed run's */
    T_ASSERT(Sweep_Exists(root, live));
    T_ASSERT(Sweep_Exists(root, "openwarcraft3-tests-12x"));
    T_ASSERT(Sweep_Exists(root, "openwarcraft3-tests-"));
    T_ASSERT(Sweep_Exists(root, "unrelated-1073741823"));
    Test_RemoveTree(root);
}

/* A run that starts while others sweep keeps its folder. Its owner file used to lie there for a moment before it was
 * locked, and a sweep in that moment took the folder for a dead run's: a run on macOS lost its files that way. */
TEST(test_temp_sweep, a_starting_run_keeps_its_folder) {
    char root[512], name[64];
    pid_t const self = getpid();
    int lost = 0;
    snprintf(root, sizeof(root), "%s", Test_TempPath("sweep-start"));
    T_EQ(Test_FreshDir(root), 0);
    pid_t const sweeper = fork();
    if (!sweeper) {
        while (getppid() == self) Test_SweepStale(root);
        _exit(0);
    }
    T_ASSERT(sweeper > 0);
    for (int i = 0; i < SWEEP_STARTS; i++) {
        snprintf(name, sizeof(name), "openwarcraft3-tests-%ld", SWEEP_DEAD_PID - i);
        const char *dir = Sweep_Make(root, name, false, false);
        int const lock = Test_LockDir(dir);
        usleep(SWEEP_WAIT);
        if (lock < 0 || !Sweep_Exists(root, name)) lost++;
        if (lock >= 0) close(lock);
        Test_RemoveTree(dir);
    }
    if (sweeper > 0) kill(sweeper, SIGKILL), waitpid(sweeper, NULL, 0);
    T_EQ(lost, 0);
    Test_RemoveTree(root);
}

/* This run's own folder holds its lock: a sweep of its parent never takes it. */
TEST(test_temp_sweep, own_folder_survives_a_sweep) {
    char root[512];
    const char *own = Test_TempPath("");
    size_t n = strlen(own);
    while (n && own[n - 1] == '/') n--;
    while (n && own[n - 1] != '/') n--;
    snprintf(root, sizeof(root), "%.*s", (int)(n ? n - 1 : 0), own);
    Test_SweepStale(root);
    T_ASSERT(Sweep_Exists(root, own + n));
}
#endif
