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
#include <spawn.h>
#include <sys/wait.h>
extern char **environ;
#endif

#include "client.h"
#include "client/cl_editor.h"
#include "client/cl_process.h"

/* This program: the executable's folder and the name it was started by. */
static bool CL_ProcessExecutable(string_t out, size_t size) {
    char *base = SDL_GetBasePath();
    cstring_t name = COM_Argv(0), slash = name ? strrchr(name, '/') : NULL, back = name ? strrchr(name, '\\') : NULL;
    if (back > slash) slash = back;
    bool const ok = base && name && *name && snprintf(out, size, "%s%s", base, slash ? slash + 1 : name) < (int)size;
    SDL_free(base);
    return ok;
}

bool CL_StartSelf(cstring_t const *args, uint32_t count) {
    PATHSTR exe;
    cstring_t argv[CL_MAX_ARGS + 2] = { exe };
    if (count > CL_MAX_ARGS || !CL_ProcessExecutable(exe, sizeof(exe))) {
        fprintf(stderr, "cannot start this program again: %s\n", count > CL_MAX_ARGS ? "too many arguments" :
                "this program's own path is unknown");
        return false;
    }
    memcpy(argv + 1, args, count * sizeof(*args));
#if defined(CL_NO_PROCESSES)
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
    CloseHandle(pi.hThread), CloseHandle(pi.hProcess);
#else
    pid_t pid;
    int const err = posix_spawn(&pid, exe, NULL, NULL, (char *const *)argv, environ);
    if (err) {
        fprintf(stderr, "cannot start %s: %s\n", exe, strerror(err));
        return false;
    }
#endif
    fprintf(stderr, "started %s %s\n", exe, count ? args[0] : "");
    return true;
}

void CL_ReapProcesses(void) {
#if !defined(_WIN32) && !defined(CL_NO_PROCESSES)
    while (waitpid(-1, NULL, WNOHANG) > 0) {}
#endif
}
