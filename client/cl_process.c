/*
 * cl_process.c - this program started again as a process of its own, not waited for: the launcher's Play and Editor
 * open the game and the editor in windows of their own, as a game launcher starts its games, and the editor's
 * test-play starts the game on the saved map (docs/first-run-setup.md, docs/editor.md). CreateProcessW on Windows,
 * with CL_EditorCommandLine's quoting; posix_spawn elsewhere. Engine code: it names no game rule.
 */
#ifdef __APPLE__
#include <TargetConditionals.h>
#endif
#if defined(__ANDROID__) || defined(__EMSCRIPTEN__) || (defined(__APPLE__) && TARGET_OS_IPHONE)
#define CL_NO_PROCESSES /* phones, tablets and the browser start no second process; they show no launcher */
#elif defined(_WIN32)
#include <winsock2.h> /* CreateProcessW; winsock2.h before windows.h, as everywhere in this unity build */
#else
#ifdef __APPLE__
#include <limits.h>
#include <mach-o/dyld.h> /* _NSGetExecutablePath: SDL_GetBasePath is Contents/Resources/ inside a .app bundle */
#endif
#include <spawn.h>
#include <sys/wait.h>
extern char **environ;
#endif

#include "client.h"
#include "client/cl_editor.h"
#include "client/cl_process.h"

#define CL_MAX_CHILDREN 8 // concurrent game/editor processes tracked for running status and early-exit reporting

typedef struct {
    bool active;
    bool editor;
#if defined(_WIN32)
    HANDLE handle;
#elif !defined(CL_NO_PROCESSES)
    pid_t pid;
#endif
} clChild_t;

static struct {
    clChild_t list[CL_MAX_CHILDREN];
    bool fail_pending;
    bool fail_editor;
    int fail_code;
} proc_state;

#ifndef CL_NO_PROCESSES
/* Record a non-zero child exit so the launcher can replace "Starting..." with an error notice. */
static void CL_ProcessRecordExit(bool editor, int code) {
    if (!code) return;
    fprintf(stderr, "child process (%s) exited with code %d\n", editor ? "editor" : "game", code);
    proc_state.fail_pending = true, proc_state.fail_editor = editor, proc_state.fail_code = code;
}

/* Reserve a tracking slot for a freshly spawned child; returns NULL when all CL_MAX_CHILDREN slots are busy. */
static clChild_t *CL_ProcessSlot(void) {
    CL_ReapProcesses();
    for (int i = 0; i < CL_MAX_CHILDREN; i++)
        if (!proc_state.list[i].active) return &proc_state.list[i];
    return NULL;
}
#endif

/* This program: the executable's path, including Contents/MacOS/ inside a macOS .app bundle. */
static bool CL_ProcessExecutable(string_t out, size_t size) {
#if defined(__APPLE__) && !defined(CL_NO_PROCESSES)
    char raw[PATH_MAX], resolved[PATH_MAX];
    uint32_t raw_size = (uint32_t)sizeof(raw);
    if (_NSGetExecutablePath(raw, &raw_size) != 0) return false;
    cstring_t path = realpath(raw, resolved);
    return snprintf(out, size, "%s", path ? path : raw) < (int)size;
#else
    char *base = SDL_GetBasePath();
    cstring_t name = COM_Argv(0), slash = name ? strrchr(name, '/') : NULL, back = name ? strrchr(name, '\\') : NULL;
    if (back > slash) slash = back;
    bool const ok = base && name && *name && snprintf(out, size, "%s%s", base, slash ? slash + 1 : name) < (int)size;
    SDL_free(base);
    return ok;
#endif
}

bool CL_StartSelf(cstring_t const *args, uint32_t count) {
    PATHSTR exe;
    cstring_t argv[CL_MAX_ARGS + 2] = { exe };
    bool const is_editor = count > 0 && args[0] && !strcmp(args[0], "-editor");
    if (count > CL_MAX_ARGS || !CL_ProcessExecutable(exe, sizeof(exe))) {
        fprintf(stderr, "cannot start this program again: %s\n", count > CL_MAX_ARGS ? "too many arguments" :
                "this program's own path is unknown");
        return false;
    }
    memcpy(argv + 1, args, count * sizeof(*args));
#if defined(CL_NO_PROCESSES)
    (void)is_editor;
    fprintf(stderr, "this platform starts no second process\n");
    return false;
#elif defined(_WIN32)
    static char line[MAX_PATHLEN * 8];
    static wchar_t wide[MAX_PATHLEN * 8];
    STARTUPINFOW si = { .cb = sizeof(si) };
    PROCESS_INFORMATION pi;
    if (!CL_EditorCommandLine(argv, count + 1, line, sizeof(line)) ||
        !MultiByteToWideChar(CP_UTF8, 0, line, -1, wide, sizeof(wide) / sizeof(*wide)) ||
        !CreateProcessW(NULL, wide, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi)) {
        fprintf(stderr, "cannot start %s (error %lu)\n", exe, GetLastError());
        return false;
    }
    CloseHandle(pi.hThread);
    clChild_t *slot = CL_ProcessSlot();
    if (slot) *slot = (clChild_t){ .active = true, .editor = is_editor, .handle = pi.hProcess };
    else CloseHandle(pi.hProcess);
#else
    pid_t pid;
    int const err = posix_spawn(&pid, exe, NULL, NULL, (char *const *)argv, environ);
    if (err) {
        fprintf(stderr, "cannot start %s: %s\n", exe, strerror(err));
        return false;
    }
    clChild_t *slot = CL_ProcessSlot();
    if (slot) *slot = (clChild_t){ .active = true, .editor = is_editor, .pid = pid };
#endif
    fprintf(stderr, "started %s %s\n", exe, count ? args[0] : "");
    return true;
}

void CL_ReapProcesses(void) {
#if defined(_WIN32)
    for (int i = 0; i < CL_MAX_CHILDREN; i++) {
        clChild_t *c = &proc_state.list[i];
        DWORD code = 0;
        if (!c->active || WaitForSingleObject(c->handle, 0) != WAIT_OBJECT_0) continue;
        if (GetExitCodeProcess(c->handle, &code)) CL_ProcessRecordExit(c->editor, (int)code);
        CloseHandle(c->handle);
        c->active = false;
    }
#elif !defined(CL_NO_PROCESSES)
    int status = 0;
    pid_t pid;
    while ((pid = waitpid(-1, &status, WNOHANG)) > 0) {
        for (int i = 0; i < CL_MAX_CHILDREN; i++) {
            clChild_t *c = &proc_state.list[i];
            if (!c->active || c->pid != pid) continue;
            int const code = WIFEXITED(status) ? WEXITSTATUS(status) : WIFSIGNALED(status) ? 128 + WTERMSIG(status) : 1;
            CL_ProcessRecordExit(c->editor, code);
            c->active = false;
            break;
        }
    }
#endif
}

uint32_t CL_ProcessRunning(bool editor) {
    uint32_t count = 0;
    for (int i = 0; i < CL_MAX_CHILDREN; i++)
        if (proc_state.list[i].active && proc_state.list[i].editor == editor) count++;
    return count;
}

bool CL_ProcessTakeFailure(bool *editor, int *code) {
    if (!proc_state.fail_pending) return false;
    if (editor) *editor = proc_state.fail_editor;
    if (code) *code = proc_state.fail_code;
    proc_state.fail_pending = false;
    return true;
}
