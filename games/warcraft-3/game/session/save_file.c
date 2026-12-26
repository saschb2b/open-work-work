/* Full-game saves are replace-on-commit (session/g_save.c). A failed serialization must never truncate the previous
 * good save. The temporary file is created in the same directory so rename is atomic on supported POSIX
 * filesystems. */
#include "session/save_file.h"
#ifdef _WIN32
#include <io.h>
/* windows.h minus winuser.h: this file needs only the kernel32 file APIs, while
 * winuser.h declares a real SetRect that conflicts with the engine's own, and
 * defines GetClassName as a macro that would rename it for every later file in
 * this unity translation unit. windef.h supplies the base types winbase.h needs
 * and still brings minwindef.h's legacy empty macros. */
#include <windef.h>
#include <winbase.h>
#undef far
#undef near
#else
#include <unistd.h>
#endif

FILE *G_OpenSaveFile(saveFile_t *save) {
    FILE *f = NULL;
    if (!save->filename || !*save->filename) return NULL;
#ifdef _WIN32
    PATHSTR directory;
    cstring_t last_slash = strrchr(save->filename, '/');
    cstring_t last_backslash = strrchr(save->filename, '\\');
    cstring_t separator = !last_slash ? last_backslash :
                          !last_backslash ? last_slash :
                          last_slash > last_backslash ? last_slash : last_backslash;
    size_t length = separator ? (size_t)(separator - save->filename) : 0;
    if (length >= sizeof(directory)) return NULL;
    if (length) { memcpy(directory, save->filename, length); directory[length] = '\0'; }
    else strlcpy(directory, ".", sizeof(directory));
    if (!GetTempFileNameA(directory, "w3s", 0, save->temporary)) return NULL;
    f = fopen(save->temporary, "w+b");
    if (!f) DeleteFileA(save->temporary);
#else
    if (snprintf(save->temporary, sizeof(save->temporary), "%s.tmpXXXXXX", save->filename) >=
        (int)sizeof(save->temporary)) return NULL;
    int fd = mkstemp(save->temporary);
    if (fd < 0) return NULL;
    f = fdopen(fd, "w+b");
    if (!f) { close(fd); remove(save->temporary); }
#endif
    return f;
}

/* Puts a whole file in the save's place and drops one that is not. The flush to disk is most of a save's stop when the
 * disk is busy (20 ms to 1.6 s, docs/architecture/host-migration.md), so a copy that another machine gets skips it, and
 * an automatic save, which nobody waits for: a power cut in the next half minute leaves the two before it. */
bool G_CloseSaveFile(saveFile_t const *save, FILE *f, bool whole) {
    bool ok = whole;
    if (ok && fflush(f)) ok = false;
#ifdef _WIN32
    if (ok && save->lasting && _commit(_fileno(f)) != 0) ok = false;
#else
    if (ok && save->lasting && fsync(fileno(f)) != 0) ok = false;
#endif
    if (fclose(f)) ok = false;
    if (ok) {
#ifdef _WIN32
        ok = MoveFileExA(save->temporary, save->filename,
                         MOVEFILE_REPLACE_EXISTING | (save->lasting ? MOVEFILE_WRITE_THROUGH : 0)) != 0;
#else
        ok = rename(save->temporary, save->filename) == 0;
#endif
    }
    if (!ok) remove(save->temporary);
    return ok;
}
