/*
 * sys_path.h — UTF-8 filesystem path helpers for Windows wide-character APIs.
 *
 * The engine stores and exchanges paths as UTF-8 (UI, cache/maplist.txt, network).
 * On Windows, narrow CRT calls (_findfirst, fopen, _stat, _mkdir, remove, rename)
 * interpret char* in the process ANSI code page, dropping or corrupting Chinese and
 * other non-ASCII filenames (issue #3574). These wrappers convert UTF-8 to UTF-16
 * and call the wide CRT/Win32 entry points, falling back to CP_ACP only for legacy
 * non-UTF-8 command-line arguments.
 */
#ifndef SYS_PATH_H
#define SYS_PATH_H

#include "shared.h"
#include <stdio.h>
#include <stdlib.h>
#include <sys/stat.h>

#ifdef _WIN32
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#undef far
#undef near
#include <direct.h>
#include <fcntl.h>
#include <io.h>
#include <wchar.h>

typedef struct __stat64 sysStat_t;

#define SYS_WIDE_PATH_MAX (MAX_PATHLEN * 2) // UTF-16 code units; matches MAX_PATHLEN * 2 narrow path buffers

static inline bool Sys_Utf8ToWide(cstring_t text, wchar_t *out, int cap) {
    if (!text || !out || cap <= 0) return false;
    if (!*text) return out[0] = L'\0', true;
    if (MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, out, cap) > 0) return true;
    if (GetLastError() != ERROR_NO_UNICODE_TRANSLATION) return false;
    return MultiByteToWideChar(CP_ACP, 0, text, -1, out, cap) > 0;
}

static inline bool Sys_WideToUtf8(wchar_t const *wide, string_t out, int cap) {
    if (!wide || !out || cap <= 0) return false;
    if (!*wide) return out[0] = '\0', true;
    return WideCharToMultiByte(CP_UTF8, 0, wide, -1, out, cap, NULL, NULL) > 0;
}

static inline bool Sys_GetenvUtf8(cstring_t name, string_t out, int cap) {
    wchar_t wname[128];
    if (!name || !out || cap <= 0 || !Sys_Utf8ToWide(name, wname, 128)) return false;
    wchar_t const *wval = _wgetenv(wname);
    return wval && *wval && Sys_WideToUtf8(wval, out, cap);
}

static inline FILE *Sys_Fopen(cstring_t path, cstring_t mode) {
    wchar_t wpath[SYS_WIDE_PATH_MAX], wmode[16];
    if (!Sys_Utf8ToWide(path, wpath, SYS_WIDE_PATH_MAX) || !Sys_Utf8ToWide(mode, wmode, 16)) return NULL;
    return _wfopen(wpath, wmode);
}

static inline int Sys_Stat(cstring_t path, sysStat_t *st) {
    wchar_t wpath[SYS_WIDE_PATH_MAX];
    if (!path || !*path || !st || !Sys_Utf8ToWide(path, wpath, SYS_WIDE_PATH_MAX)) return -1;
    return _wstat64(wpath, st);
}

static inline bool Sys_StatIsDir(sysStat_t const *st) { return (st->st_mode & _S_IFDIR) != 0; }
static inline bool Sys_StatIsReg(sysStat_t const *st) { return (st->st_mode & _S_IFREG) != 0; }

static inline int Sys_Mkdir(cstring_t path) {
    wchar_t wpath[SYS_WIDE_PATH_MAX];
    return Sys_Utf8ToWide(path, wpath, SYS_WIDE_PATH_MAX) ? _wmkdir(wpath) : -1;
}

static inline bool Sys_AccessWrite(cstring_t path) {
    wchar_t wpath[SYS_WIDE_PATH_MAX];
    return Sys_Utf8ToWide(path, wpath, SYS_WIDE_PATH_MAX) && _waccess(wpath, 2) == 0;
}

static inline int Sys_Remove(cstring_t path) {
    wchar_t wpath[SYS_WIDE_PATH_MAX];
    return Sys_Utf8ToWide(path, wpath, SYS_WIDE_PATH_MAX) ? _wremove(wpath) : -1;
}

static inline int Sys_Rename(cstring_t old_path, cstring_t new_path) {
    wchar_t wold[SYS_WIDE_PATH_MAX], wnew[SYS_WIDE_PATH_MAX];
    if (!Sys_Utf8ToWide(old_path, wold, SYS_WIDE_PATH_MAX) || !Sys_Utf8ToWide(new_path, wnew, SYS_WIDE_PATH_MAX))
        return -1;
    return _wrename(wold, wnew);
}

static inline FILE *Sys_OpenPartFile(cstring_t path) {
    wchar_t wpath[SYS_WIDE_PATH_MAX];
    if (!Sys_Utf8ToWide(path, wpath, SYS_WIDE_PATH_MAX)) return NULL;
    int fd = _wopen(wpath, _O_WRONLY | _O_CREAT | _O_EXCL | _O_BINARY, _S_IREAD | _S_IWRITE);
    if (fd < 0) return NULL;
    FILE *file = _fdopen(fd, "wb");
    if (!file) _close(fd);
    return file;
}

#else

#include <fcntl.h>
#include <unistd.h>

typedef struct stat sysStat_t;

static inline bool Sys_GetenvUtf8(cstring_t name, string_t out, int cap) {
    if (!name || !out || cap <= 0) return false;
    cstring_t val = getenv(name);
    return val && *val && snprintf(out, (size_t)cap, "%s", val) < cap;
}

static inline FILE *Sys_Fopen(cstring_t path, cstring_t mode) { return path && mode ? fopen(path, mode) : NULL; }
static inline int Sys_Stat(cstring_t path, sysStat_t *st) { return path && *path && st ? stat(path, st) : -1; }
static inline bool Sys_StatIsDir(sysStat_t const *st) { return S_ISDIR(st->st_mode); }
static inline bool Sys_StatIsReg(sysStat_t const *st) { return S_ISREG(st->st_mode); }
static inline int Sys_Mkdir(cstring_t path) { return mkdir(path, 0755); }
static inline bool Sys_AccessWrite(cstring_t path) { return access(path, W_OK) == 0; }
static inline int Sys_Remove(cstring_t path) { return remove(path); }
static inline int Sys_Rename(cstring_t old_path, cstring_t new_path) { return rename(old_path, new_path); }

static inline FILE *Sys_OpenPartFile(cstring_t path) {
    int fd = open(path, O_WRONLY | O_CREAT | O_EXCL, 0666);
    if (fd < 0) return NULL;
    FILE *file = fdopen(fd, "wb");
    if (!file) close(fd);
    return file;
}

#endif

#endif
