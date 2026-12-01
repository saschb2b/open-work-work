/*
 * test_threads.c — state the local server thread and the client thread share (docs/architecture/threads.md): MPQ
 * reads and cvars from two threads at once. Part of the test-commands binary.
 */

#include <stdio.h>
#include <string.h>

#include "common.h"
#include "test.h"

/* POSIX threads; the Windows build does not run this harness. */
#ifndef _WIN32
#include <pthread.h>

void test_commands_setup(void);

/* The local server thread and the client thread read the same archives (docs/architecture/threads.md). Each MPQ has
 * one read position and one sector buffer, so without the archive lock two readers mixed each other's bytes. */
static cstring_t const fs_thread_files[] = {
    "Units\\AbilityData.slk", "Units\\AbilityMetaData.slk", "Units\\AbilityBuffData.slk", "UI\\CampaignStrings.txt",
};
#define FS_THREAD_FILES (sizeof(fs_thread_files) / sizeof(fs_thread_files[0]))
#define FS_THREAD_ROUNDS 40 // reads of every file per thread; enough for the two threads' reads to interleave
static struct { void *data[FS_THREAD_FILES]; uint32_t size[FS_THREAD_FILES]; } fs_thread_reference;

static void *Test_ReadArchiveFiles(void *mismatches) {
    FOR_LOOP(round, FS_THREAD_ROUNDS) FOR_LOOP(i, FS_THREAD_FILES) {
        uint32_t size = 0;
        void *data = FS_ReadFile(fs_thread_files[i], &size);
        if (!data || size != fs_thread_reference.size[i] || memcmp(data, fs_thread_reference.data[i], size))
            (*(uint32_t *)mismatches)++;
        FS_FreeFile(data);
    }
    return NULL;
}

TEST(commands, archive_reads_from_two_threads_return_whole_files) {
    pthread_t thread;
    uint32_t mismatches[2] = { 0 };
    test_commands_setup();
    FOR_LOOP(i, FS_THREAD_FILES) {
        fs_thread_reference.data[i] = FS_ReadFile(fs_thread_files[i], &fs_thread_reference.size[i]);
        T_NOT_NULL(fs_thread_reference.data[i]);
        if (!fs_thread_reference.data[i]) return;
    }
    T_EQ(pthread_create(&thread, NULL, Test_ReadArchiveFiles, &mismatches[1]), 0);
    Test_ReadArchiveFiles(&mismatches[0]);
    pthread_join(thread, NULL);
    T_EQ(mismatches[0], 0u);
    T_EQ(mismatches[1], 0u);
    FOR_LOOP(i, FS_THREAD_FILES) FS_FreeFile(fs_thread_reference.data[i]);
}

/* A value Cvar_String handed out stays readable after a Cvar_Set while the server thread may be reading it; it is
 * freed only at Cvar_ReleaseRetired, which the main loop calls between server frames. Same-length values: freed
 * memory would be reused for the new value. */
TEST(commands, replaced_cvar_value_stays_readable_until_released) {
    test_commands_setup();
    Cvar_Set("test_retire", "old-value-1");
    Cvar_SetConcurrent(true);
    cstring_t const before = Cvar_String("test_retire", "");
    Cvar_Set("test_retire", "new-value-2");
    T_STREQ(before, "old-value-1");
    T_STREQ(Cvar_String("test_retire", ""), "new-value-2");
    Cvar_ReleaseRetired();
    Cvar_SetConcurrent(false);
}

#define CVAR_THREAD_NAMES 2000 // cvars each thread creates; without cvar_lock this corrupted the heap 2 runs in 3
static void *Test_CreateCvars(void *prefix) {
    FOR_LOOP(i, CVAR_THREAD_NAMES) {
        char name[32];
        snprintf(name, sizeof(name), "test_%s_%u", (char const *)prefix, (unsigned)i);
        Cvar_Set(name, "1");
        Cvar_Set(name, "2");
        (void)Cvar_Integer("dedicated", 0);
    }
    return NULL;
}

/* Both threads create and set cvars at once: every one must exist afterwards. */
TEST(commands, cvars_created_from_two_threads_all_exist) {
    pthread_t thread;
    uint32_t found = 0;
    test_commands_setup();
    Cvar_SetConcurrent(true);
    T_EQ(pthread_create(&thread, NULL, Test_CreateCvars, "server"), 0);
    Test_CreateCvars("client");
    pthread_join(thread, NULL);
    Cvar_ReleaseRetired();
    Cvar_SetConcurrent(false);
    FOR_LOOP(i, CVAR_THREAD_NAMES) {
        char name[32];
        snprintf(name, sizeof(name), "test_server_%u", (unsigned)i);
        found += Cvar_Integer(name, 0) == 2;
        snprintf(name, sizeof(name), "test_client_%u", (unsigned)i);
        found += Cvar_Integer(name, 0) == 2;
    }
    T_EQ(found, 2u * CVAR_THREAD_NAMES);
}
#endif
