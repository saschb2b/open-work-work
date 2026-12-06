/*
 * ed_folder.c - Open and Save As remember their last folder (ed_folder.h, docs/editor/last-folder.md). World Editor
 * 1.29.2 opens and saves with Windows' file dialog, which starts where the last one ended; the editor's dialogs are a
 * field over the game's map paths, and began empty and at Maps every time. The folders are cvars of the user's
 * config, set through the console (seta) and written at once: the editor's host writes no config when it closes.
 */
#include "ed_folder.h"
#include <stdio.h>
#include <stdlib.h>

static cstring_t const ed_folder_cvars[ED_FOLDER_COUNT] = {
    [ED_FOLDER_OPEN] = "ed_open_folder",
    [ED_FOLDER_SAVE] = "ed_save_folder",
};

/* The console reads \" and \\ inside quotes as a quote and a backslash, so the folder's are written that way; the
 * cvar has the folder from the next frame on, before a dialog can open again. A frame-limited run is a test or a diagnostic and leaves the user's config as it is, as the game's own quit does. */
void Ed_FolderRemember(edFolder_t which, cstring_t path) {
    cstring_t const back = strrchr(path, '\\'), fore = strrchr(path, '/'), end = back > fore ? back : fore;
    char cmd[2 * MAX_PATHLEN + 64];
    size_t n = (size_t)snprintf(cmd, sizeof(cmd), "seta %s \"", ed_folder_cvars[which]);
    if (!end || end == path || (size_t)(end - path) >= MAX_PATHLEN) return;
    for (cstring_t p = path; p < end; p++) {
        if (*p == '"' || *p == '\\') cmd[n++] = '\\';
        cmd[n++] = *p;
    }
    bool const keep = atoi(ed.ei.CvarString("com_frame_limit", "0")) <= 0;
    snprintf(cmd + n, sizeof(cmd) - n, "\"\n%s", keep ? "writeconfig\n" : "");
    ed.ei.InsertText(cmd);
}

void Ed_FolderName(edFolder_t which, cstring_t def, cstring_t base, char *out, size_t size) {
    cstring_t const kept = ed.ei.CvarString(ed_folder_cvars[which], ""), folder = *kept ? kept : def;
    if (snprintf(out, size, "%s%s%s", folder, *folder ? "\\" : "", base) >= (int)size) out[0] = '\0';
}
