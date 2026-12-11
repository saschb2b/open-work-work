/*
 * ed_folder.h - the folders Open and Save As remember (ed_folder.c, docs/editor/last-folder.md): Open's field starts
 * in the folder the last map was opened from, Save As suggests a new map's name in the folder the last one was saved
 * to. ed_ui.c's dialogs call it.
 */
#ifndef ed_folder_h
#define ed_folder_h

#include "ed_local.h"

/* Which dialog's folder: each is a cvar kept in the user's config (ed_folder_cvars). */
typedef enum { ED_FOLDER_OPEN, ED_FOLDER_SAVE, ED_FOLDER_COUNT } edFolder_t;

/* The folder of a map path (Maps\Mine\Map.w3x: Maps\Mine) remembered for a dialog, for this run and the next. A path
 * without a folder leaves it as it was. */
void Ed_FolderRemember(edFolder_t which, cstring_t path);
/* A dialog's field as it opens: the remembered folder (def when none is remembered; empty: none), its separator and
 * base. Empty when that does not fit the field: no suggestion rather than a cut one. */
void Ed_FolderName(edFolder_t which, cstring_t def, cstring_t base, char *out, size_t size);

#endif
