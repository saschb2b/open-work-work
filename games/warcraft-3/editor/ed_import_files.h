/*
 * ed_import_files.h - the Import Manager's work on many files (ed_import_files.c, docs/editor/import-manager.md):
 * Import Files takes a disk folder, Export All Files writes every imported file below one. A dropped folder
 * (ed_dropfile.c) joins the same way. ed_import.c's File menu runs them; each import goes through its Ed_ImportDisk.
 */
#ifndef ed_import_files_h
#define ed_import_files_h

#include "ed_local.h"

void Ed_ImportFilesLoad(void);
/* A disk path into the map: a file as Import File puts it, a folder as every file in it and below it, the folder's
 * own under war3mapImported\ and a subfolder's at its path below the folder ("Textures\Skin.blp"). *tried grows by
 * the files taken; returns how many joined. The caller opens a batch around it, so they are one edit. */
uint32_t Ed_ImportTree(cstring_t disk, uint32_t *tried);
/* Import Files' OK: the folder (or file) as one edit, what joined on the status bar; true when any joined. */
bool Ed_ImportFolder(cstring_t dir);
/* Export All Files' OK: each listed file at its archive path below dir, its folders made; true when all were
 * written, the count on the status bar, else the first refusal stays on it. */
bool Ed_ImportExportAll(cstring_t dir);

#endif
