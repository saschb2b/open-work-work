/*
 * ed_start.h - the Start panel (ed_start.c, docs/editor/start-page.md): with no map open, the centre lists the recent
 * maps above New, Open and Open map file, and a map file dropped onto the window opens. ed_ui.c draws it, ed_main.c
 * hands it a drop, ed_search.c puts Open map file in the Command Palette.
 */
#ifndef ed_start_h
#define ed_start_h

#include "ed_local.h"

/* Texts beyond World Editor 1.29.2, which has no start page and no strings for one; New and Open are its menu's. */
#define ED_START_RECENT "Recent maps"
#define ED_START_NONE "No recent maps yet: a map you open or save is listed here."
#define ED_START_OPENFILE "Open Map File..."
#define ED_START_DROP "Or drop a .w3m or .w3x file onto this window. A map from outside the game's folders is copied into your Maps folder; the file itself is never written."

/* ed_ui.c, each frame: the panel in the centre while no map is open. */
void Ed_StartFrame(void);
/* A map file on disk (the picker's, a drop's) into the user's Maps folder, then opened as Open does, with the
 * question first when the open map has changes. False, with World Editor's error on the status bar, when it is not a
 * map the game reads or the folder does not take it. */
bool Ed_StartFile(cstring_t disk);
/* Open Map File: the system's picker, then Ed_StartFile. */
void Ed_StartPick(void);

#endif
