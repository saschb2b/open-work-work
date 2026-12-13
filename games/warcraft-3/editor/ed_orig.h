/*
 * ed_orig.h - the original a first save keeps (ed_orig.c, docs/editor/original-map.md): the first time a save writes
 * over a map file the editor did not write, the file is copied once as <name>.orig.w3x (or .w3m), never overwritten
 * afterwards. ed_doc.c's Ed_Write calls it before the backup.
 */
#ifndef ed_orig_h
#define ed_orig_h

#include "ed_local.h"

#define ED_ORIG_EXT ".orig" /* before the map's extension (Map.orig.w3x): the game lists and opens it as a map */

/* Before Save or Save As replaces the file at disk. True when there is nothing to keep (no file yet: the editor
 * writes it, and remembers that; one it created this run; an .orig or a .bak beside it already) or the copy was
 * written; false, with World Editor's error on the status bar, when it was not: the save then does not happen. */
bool Ed_Orig(cstring_t disk);

#endif
