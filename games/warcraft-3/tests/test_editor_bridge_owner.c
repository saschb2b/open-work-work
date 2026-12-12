/*
 * test_editor_bridge_owner.c - one editor per AI bridge folder (client/cl_editor_bridge.c, docs/editor/ai-bridge.md).
 * A second editor started on a folder a live one serves wrote its own session.json over the first's, and both then
 * took requests from the one request.cmd: a client's commands ran in whichever editor read the file first, and the
 * first to quit removed the session the other still served. The second now leaves the folder to the first; a
 * session.json of a process that has ended is a leftover, and the folder is taken. The test runs the host's real
 * loop with ed_bridge set, as a launched editor does.
 */
#include <stdio.h>
#include <string.h>
#ifdef _WIN32
#include <process.h>
#define TO_SELF() ((int)_getpid())
#define TO_ALIVE 4 // pid; Windows' System process, always running and never this one
#else
#include <unistd.h>
#define TO_SELF() ((int)getpid())
#define TO_ALIVE 1 // pid; init, always running and never this one
#endif

#include "test_editor.h"

#define TO_TEXT 1024        // bytes; a session.json and its path fit well inside
#define TO_GONE 2147483000  // pid; above every system's pid limit, so no process has it

static char to_dir[TO_TEXT];
static int to_pid; /* the session.json the folder holds before the editor starts */

static void TO_Session(char *text, size_t size) {
    char path[TO_TEXT + 32];
    snprintf(path, sizeof(path), "%s/session.json", to_dir);
    FILE *f = fopen(path, "rb");
    size_t const n = f ? fread(text, 1, size - 1, f) : 0;
    if (f) fclose(f);
    text[n] = '\0';
}

static void TO_Step(void) {
    char text[TO_TEXT], want[64];
    if (!ed.doc.open) return;
    TO_Session(text, sizeof(text));
    snprintf(want, sizeof(want), "\"pid\":%d,", to_pid == TO_ALIVE ? TO_ALIVE : TO_SELF());
    T_NOT_NULL(strstr(text, want));
    TE_Close(), te.stage++;
}

/* A folder holding session.json with pid, then an editor started on it. */
static void TO_Run(int pid) {
    char path[TO_TEXT + 32];
    to_pid = pid;
    TE_Begin(TO_Step);
    snprintf(to_dir, sizeof(to_dir), "%s/bridge-owner", te.home);
    T_ASSERT(FS_CreateDirectoryPath(to_dir));
    snprintf(path, sizeof(path), "%s/session.json", to_dir);
    FILE *f = fopen(path, "wb");
    T_NOT_NULL(f);
    if (f) fprintf(f, "{\"pid\":%d,\"api\":6,\"dir\":\"%s\"}\n", pid, to_dir), fclose(f);
    Cvar_Set("ed_bridge", to_dir);
    TE_Run(TE_PATHING);
    T_EQ(te.stage, 1u);
    Cvar_Set("ed_bridge", "");
}

TEST(editor_bridge_owner, a_live_editors_folder_is_left_to_it_and_a_leftover_session_is_taken) {
    char text[TO_TEXT], want[32];
    TO_Run(TO_ALIVE);
    TO_Session(text, sizeof(text));
    snprintf(want, sizeof(want), "\"pid\":%d,", TO_ALIVE);
    T_NOT_NULL(strstr(text, want)); /* the live one's session, not removed at the editor's end */
    TO_Run(TO_GONE);
    TO_Session(text, sizeof(text));
    T_EQ(text[0], '\0'); /* taken, then removed at the editor's end */
}
