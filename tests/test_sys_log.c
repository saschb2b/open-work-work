/*
 * test_sys_log.c - common/sys_log.c: on Windows stderr has a buffer, and what a process wrote is in its log file
 * though it then crashed, aborted or ran on writing nothing more. Each test starts this test program again with
 * TSL_ENV naming how the child ends and its stderr in a file; the child does that before main (TSL_Child), and the
 * parent reads the file. Other platforms leave stderr as it was, and these tests are Windows's.
 */
#include "test.h"
#include "common/common.h"
#ifdef _WIN32
#include <winsock2.h> /* CreateProcessW */
#include <stdlib.h>
#include <string.h>

#define TSL_ENV "OWW_SYS_LOG_CHILD" // environment variable; how the child ends: crash, abort or wait
#define TSL_LINE "sys_log child: the last line before it ends" // written with a newline, which text mode makes \r\n
#define TSL_FRESH_MS 50     // ms; a line in the file this soon after the buffer was set can only mean there is none:
                            // half of sys_log.c's SYS_LOG_FLUSH_MS (100), so the timer has not run yet
#define TSL_WAIT_MS 1000    // ms; the "wait" child sleeps this long, ten flush periods, before ending unflushed
#define TSL_UNBUFFERED 2    // exit code; the child's line reached the file before any flush could have run
#define TSL_UNFLUSHED 4     // exit code; the "wait" child's line was still not in the file after TSL_WAIT_MS
#define TSL_TIMEOUT_MS 30000 // ms; the longest the parent waits for a child

static LONGLONG TSL_LogSize(void) {
    LARGE_INTEGER size;
    return GetFileSizeEx(GetStdHandle(STD_ERROR_HANDLE), &size) ? size.QuadPart : -1;
}

/* The child: buffer stderr as main does, write one line, check it is still in the buffer, then end as TSL_ENV says.
 * Before main, so the test runner has written nothing to stderr yet and setvbuf comes first, as in the game. */
__attribute__((constructor)) static void TSL_Child(void) {
    cstring_t const how = getenv(TSL_ENV);
    if (!how) return;
    SetErrorMode(SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX); /* no Windows Error Reporting window for the crash */
    _set_error_mode(_OUT_TO_STDERR); /* abort's message goes to stderr, not to a message box */
    DWORD const start = GetTickCount();
    Sys_LogBuffer();
    LONGLONG const before = TSL_LogSize();
    fputs(TSL_LINE "\n", stderr);
    if (TSL_LogSize() != before && GetTickCount() - start < TSL_FRESH_MS) _exit(TSL_UNBUFFERED);
    if (!strcmp(how, "abort")) abort();
    if (!strcmp(how, "crash")) RaiseException(EXCEPTION_ACCESS_VIOLATION, 0, 0, NULL);
    Sleep(TSL_WAIT_MS);
    _exit(TSL_LogSize() > before ? 0 : TSL_UNFLUSHED); /* measured before _exit, which writes the buffer itself */
}

/* This test program again, as the child that ends as how says, with its stderr in a file: its exit code, and its log
 * in out. */
static DWORD TSL_Run(cstring_t how, char *out, size_t size) {
    cstring_t const path = Test_TempPath("sys-log-child.log");
    SECURITY_ATTRIBUTES sa = { .nLength = sizeof(sa), .bInheritHandle = TRUE };
    HANDLE const log = CreateFileA(path, GENERIC_WRITE, FILE_SHARE_READ, &sa, CREATE_ALWAYS, 0, NULL);
    STARTUPINFOW si = { .cb = sizeof(si), .dwFlags = STARTF_USESTDHANDLES, .hStdError = log };
    PROCESS_INFORMATION pi;
    wchar_t exe[MAX_PATH], line[MAX_PATH + 32];
    DWORD const named = GetModuleFileNameW(NULL, exe, MAX_PATH);
    DWORD code = 0;
    FILE *file;
    size_t len = 0;
    T_ASSERT(log != INVALID_HANDLE_VALUE);
    T_ASSERT(named > 0 && named < MAX_PATH);
    swprintf(line, sizeof(line) / sizeof(*line), L"\"%ls\" sys_log.none", exe);
    SetEnvironmentVariableA(TSL_ENV, how);
    BOOL const started = CreateProcessW(exe, line, NULL, NULL, TRUE, 0, NULL, NULL, &si, &pi);
    SetEnvironmentVariableA(TSL_ENV, NULL);
    CloseHandle(log);
    T_ASSERT(started);
    if (started) {
        T_EQ(WaitForSingleObject(pi.hProcess, TSL_TIMEOUT_MS), WAIT_OBJECT_0);
        GetExitCodeProcess(pi.hProcess, &code);
        CloseHandle(pi.hThread), CloseHandle(pi.hProcess);
    }
    if ((file = fopen(path, "rb"))) len = fread(out, 1, size - 1, file), fclose(file);
    out[len] = '\0';
    return code;
}

/* A crash ends the process without unloading msvcrt.dll: only sys_log.c's crash filter writes the line. */
TEST(sys_log, a_crash_writes_the_buffered_line) {
    char log[4096];
    T_EQ(TSL_Run("crash", log, sizeof(log)), (DWORD)EXCEPTION_ACCESS_VIOLATION);
    T_NOT_NULL(strstr(log, TSL_LINE));
}

/* msvcrt.dll writes the buffer as abort's _exit unloads it; a CRT that did not would lose the line here. */
TEST(sys_log, an_abort_writes_the_buffered_line) {
    char log[4096];
    T_EQ(TSL_Run("abort", log, sizeof(log)), 3u); /* abort's _exit(3) */
    T_NOT_NULL(strstr(log, TSL_LINE));
}

/* A program that runs on and writes nothing more, like a hung one, has its line in the file from the timer. */
TEST(sys_log, the_timer_writes_a_line_while_the_program_runs) {
    char log[4096];
    T_EQ(TSL_Run("wait", log, sizeof(log)), 0u);
    T_NOT_NULL(strstr(log, TSL_LINE));
}
#endif
