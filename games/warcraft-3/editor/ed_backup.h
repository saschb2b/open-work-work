/*
 * ed_backup.h - the backup a save leaves behind (ed_backup.c, docs/editor/backup.md): before Save or Save As writes
 * over a map file, the file as it was is copied beside it as <name>.bak. ed_doc.c's Ed_Write calls it.
 */
#ifndef ed_backup_h
#define ed_backup_h

#include "ed_local.h"

#define ED_BACKUP_EXT ".bak" /* after the map's whole name (Map.w3x.bak), so the game's map list does not take it */

/* The file at disk copied to disk + ED_BACKUP_EXT before a save replaces it. True when there is nothing to keep (no
 * file yet, or ed_backup is 0) or the copy was written; false, with World Editor's error on the status bar, when it
 * was not: the save then does not happen, and the file stays as it was. */
bool Ed_Backup(cstring_t disk);
/* The file at disk copied to to, byte for byte; false when either side fails (ed_orig.c copies with it too). */
bool Ed_BackupCopy(cstring_t disk, cstring_t to);

#endif
