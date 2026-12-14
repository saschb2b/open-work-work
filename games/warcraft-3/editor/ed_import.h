/*
 * ed_import.h - World Editor's Import Manager (ed_import.c, docs/editor/import-manager.md): the Module menu's window
 * on the map's imported files, war3map.imp and the files of the archive it lists. Import a file from disk, export
 * one, change its path or its "use custom path" flag, delete it; each is one edit of whole files (ed_filecmd.h).
 * ed_we.c hands it the strings and the layout, ed_ui.c the menu item, the window and the dialogs, ed_doc.c a map's
 * close and an edit's undo.
 */
#ifndef ed_import_h
#define ed_import_h

#include "ed_module.h"
#include "games/warcraft-3/common/w3_imports.h"

void Ed_LoadImport(stbIniCache_t const *strings);
void Ed_ImportLayout(stbIniCache_t const *layout);
void Ed_ImportOpen(void);
void Ed_ImportClose(void);
/* The map closed, or an edit of its files was undone or redone: the choice is of the list as it is now. */
void Ed_ImportReset(void);
bool Ed_ImportShortcut(SDL_Event const *e);
void Ed_ImportFrame(void);
/* The module's dialog, while DLG_MODULE is up; false when it has none up. */
bool Ed_ImportDialog(void);
/* A disk file into the map under war3mapImported\ by its name, as Import File puts it, or at path as written (a
 * custom path: a dropped folder's subfolder, ed_import_files.c); one edit of whole files (several in an open batch
 * are one entry of the history: a drop, ed_dropfile.c); false with World Editor's error on the status bar and in the
 * log when it does not join. */
bool Ed_ImportDisk(cstring_t disk, cstring_t path);
/* Bytes into the map as Ed_ImportDisk puts a disk file's: under war3mapImported\ by name, or with custom at path as
 * written; the new entry is the chosen one. ed_import_dis.c's disabled icons. */
bool Ed_ImportAdd(cstring_t path, bool custom, uint8_t const *bytes, uint32_t size);
/* Entry index's bytes to a disk file, as Export File writes them; false with World Editor's error when they are not
 * all written. */
bool Ed_ImportWrite(uint32_t index, cstring_t disk);
/* The Sound Editor's too (ed_sound.c): a file of the map as the list names it, its entry's path in the archive. */
uint32_t Ed_ImportCount(void);
void Ed_ImportPath(uint32_t index, char *out, size_t size);

#endif
