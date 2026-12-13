/*
 * ed_orig.c - the original a first save keeps (ed_orig.h, docs/editor/original-map.md). The editor saves in place
 * with no question (owner decision, 2026-12-06), and its backup (ed_backup.c) is the file of before the last save
 * only: a second Ctrl+S on a downloaded map lost the map as it came. So the first save over a map the editor did not
 * write copies it once beside it as <name>.orig.w3x, which no later save touches: undo beats a confirm (Nielsen's
 * error prevention, the game-design skill's guidance-and-feedback page), and the original is always one rename away.
 *
 * "Did not write" is known without a mark in the map: a file the editor creates (Save As to a new name, New Map's
 * first save) is remembered for the run, and a file with a .bak beside it was saved over before, by this editor, so
 * its original is gone already and a copy of it now would be no original.
 */
#include "ed_orig.h"
#include "ed_backup.h"
#include <stdio.h>

#define ED_ORIG_MINE 32 // disk files the editor created this run, kept in a ring: more maps than one session saves new

static struct {
    PATHSTR mine[ED_ORIG_MINE]; /* files the editor created this run: their first content is its own */
    uint32_t count;
} ed_og;

static bool Ed_OrigExists(cstring_t disk) {
    FILE *f = fopen(disk, "rb");
    if (f) fclose(f);
    return f != NULL;
}

/* <stem>.orig<ext>: the extension after the last dot of the file's name, not of a folder's. */
static bool Ed_OrigName(cstring_t disk, char *out, size_t size) {
    cstring_t const dot = strrchr(disk, '.'), back = strrchr(disk, '\\'), fore = strrchr(disk, '/');
    if (!dot || (back && dot < back) || (fore && dot < fore)) return false;
    return snprintf(out, size, "%.*s" ED_ORIG_EXT "%s", (int)(dot - disk), disk, dot) < (int)size;
}

bool Ed_Orig(cstring_t disk) {
    char orig[MAX_PATHLEN + sizeof(ED_ORIG_EXT)], bak[MAX_PATHLEN + sizeof(ED_BACKUP_EXT)];
    if (!Ed_OrigExists(disk)) {
        snprintf(ed_og.mine[ed_og.count++ % ED_ORIG_MINE], sizeof(PATHSTR), "%s", disk);
        return true;
    }
    FOR_LOOP(i, MIN(ed_og.count, ED_ORIG_MINE)) if (!strcmp(ed_og.mine[i], disk)) return true;
    if (!Ed_OrigName(disk, orig, sizeof(orig))) {
        fprintf(stderr, "editor: %s has no extension to put %s before; no original is kept\n", disk, ED_ORIG_EXT);
        return true;
    }
    snprintf(bak, sizeof(bak), "%s" ED_BACKUP_EXT, disk);
    if (Ed_OrigExists(orig) || Ed_OrigExists(bak)) return true;
    if (Ed_BackupCopy(disk, orig)) return true;
    Ed_Fail(S_ERROR_CANTSAVE, orig, "the original of %s does not write", disk);
    return false;
}
