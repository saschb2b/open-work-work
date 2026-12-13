/*
 * ed_dropfile.h - files dropped onto the editor's window (ed_dropfile.c, docs/editor/drop-import.md): a map file
 * (.w3m, .w3x) opens through the Start panel's way (ed_start.c); any other file is imported into the open map as the
 * Import Manager's Import File puts it, every file of one drop together one entry of the history, so one Undo takes
 * the whole drop back. ed_main.c hands it the window's events.
 */
#ifndef ed_dropfile_h
#define ed_dropfile_h

#include "ed_local.h"

/* Texts beyond World Editor 1.29.2, which takes no drop: "%u" the files that joined, and the drop's refusals. */
#define ED_DROP_DONE "Imported %u of %u dropped files"
#define ED_DROP_NOMAP "Open a map before dropping files to import into it"
#define ED_DROP_MIXED "A drop with a map opens the map; drop the other files onto it again"

/* SDL's drop events: the files between SDL_DROPBEGIN and SDL_DROPCOMPLETE are taken together at the end, a
 * SDL_DROPFILE outside them (a host or a test that sends one alone) at once. True when the event was a drop's. */
bool Ed_DropEvent(SDL_Event const *e);
/* One drop's files: the first map opens, else the files are imported as one edit; refused, and logged, while a
 * dialog is up. */
void Ed_DropFiles(cstring_t const *paths, uint32_t count);

#endif
