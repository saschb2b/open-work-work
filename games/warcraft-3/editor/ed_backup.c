/*
 * ed_backup.c - a backup of the map on every save (ed_backup.h, docs/editor/backup.md). World Editor 1.29.2 keeps
 * none: a save that went wrong, or one made a minute too early, cost the map. Its 1.31 writes a backup file with each
 * save; so does the editor, as a copy of the file it is about to replace.
 */
#include "ed_backup.h"
#include <stdio.h>
#include <stdlib.h>

#define ED_BACKUP_CHUNK 65536 // bytes; the copy's buffer: a map is 100 KB to 8 MB, copied in a few dozen reads

/* A copy, not a rename: were the save to fail after a rename, the map's own name would hold no file at all. */
bool Ed_BackupCopy(cstring_t disk, cstring_t to) {
    FILE *in = fopen(disk, "rb"), *out = in ? fopen(to, "wb") : NULL;
    uint8_t *buf = malloc(ED_BACKUP_CHUNK);
    bool ok = out && buf;
    for (size_t n; ok && (n = fread(buf, 1, ED_BACKUP_CHUNK, in));) ok = fwrite(buf, 1, n, out) == n;
    ok = ok && !ferror(in);
    free(buf);
    if (in) fclose(in);
    if (out && fclose(out)) ok = false;
    return ok;
}

bool Ed_Backup(cstring_t disk) {
    char bak[MAX_PATHLEN + sizeof(ED_BACKUP_EXT)];
    FILE *in;
    if (!atoi(ed.ei.CvarString("ed_backup", "1")) || !(in = fopen(disk, "rb"))) return true;
    fclose(in);
    snprintf(bak, sizeof(bak), "%s" ED_BACKUP_EXT, disk);
    bool const ok = Ed_BackupCopy(disk, bak);
    if (!ok) Ed_Fail(S_ERROR_CANTSAVE, bak, "the backup of %s does not write; ed_backup 0 saves without one", disk);
    return ok;
}
