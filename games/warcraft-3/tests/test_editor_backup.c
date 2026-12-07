/*
 * test_editor_backup.c - the backup a save leaves behind (games/warcraft-3/editor/ed_backup.c,
 * docs/editor/backup.md) with test_editor.h's hand, on the Codec maps of each edition: a first save has nothing to
 * keep, each later one keeps the file it replaces as <name>.bak, ed_backup 0 keeps none, test-play's copy has none,
 * and a backup that does not write stops the save with World Editor's error.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#define tb_mkdir(path) _mkdir(path)
#define tb_rmdir(path) _rmdir(path)
#else
#include <sys/stat.h>
#include <unistd.h>
#define tb_mkdir(path) mkdir(path, 0755)
#define tb_rmdir(path) rmdir(path)
#endif

#include "games/warcraft-3/editor/ed_backup.h"
#include "test_editor.h"

/* An edition: its fs_expansion, the Codec map, where Save As puts it, test-play's copy of that, Save As's title and
 * World Editor's error. */
static struct {
    cstring_t expansion, map, saved, test, save_as, error;
} const tb_editions[] = {
    { "0", "Maps\\Codec\\RoC.w3m", "Maps\\Backup\\Map.w3m", "Maps\\Test\\Map.w3m", "Karte speichern unter-R",
      "Datei kann nicht gespeichert werden-R" },
    { "1", "Maps\\Codec\\TFT.w3x", "Maps\\Backup\\Map.w3x", "Maps\\Test\\Map.w3x", "Karte speichern unter-X",
      "Datei kann nicht gespeichert werden-X" },
};

static uint32_t tb_ed;
static uint8_t *tb_was;  /* the map's file before the save under way */
static uint32_t tb_size;

/* The disk path of a user map path's backup. */
static cstring_t TB_BakPath(cstring_t path) {
    static char bak[MAX_PATHLEN + sizeof(ED_BACKUP_EXT)];
    PATHSTR disk;
    T_ASSERT(FS_UserMapDiskPath(path, disk, sizeof(disk)));
    snprintf(bak, sizeof(bak), "%s" ED_BACKUP_EXT, disk);
    return bak;
}

/* A backup's bytes; NULL when there is none. */
static uint8_t *TB_Bak(cstring_t path, uint32_t *size) {
    FILE *f = fopen(TB_BakPath(path), "rb");
    long const n = f && !fseek(f, 0, SEEK_END) ? ftell(f) : -1;
    uint8_t *data = n > 0 ? malloc((size_t)n) : NULL;
    if (data && (fseek(f, 0, SEEK_SET) || fread(data, 1, (size_t)n, f) != (size_t)n)) free(data), data = NULL;
    if (f) fclose(f);
    return *size = data ? (uint32_t)n : 0, data;
}

/* The map's file as it is now, kept for the comparison after the next save. */
static void TB_Keep(void) {
    free(tb_was);
    tb_was = TE_ReadSaved(tb_editions[tb_ed].saved, &tb_size);
    T_NOT_NULL(tb_was);
}

/* Whether the backup is the file kept before the last save, and the map's file is another one now. */
static bool TB_BackedUp(void) {
    uint32_t bak_size = 0, now_size = 0;
    uint8_t *bak = TB_Bak(tb_editions[tb_ed].saved, &bak_size), *now = TE_ReadSaved(tb_editions[tb_ed].saved, &now_size);
    bool const kept = bak && tb_was && bak_size == tb_size && !memcmp(bak, tb_was, tb_size);
    bool const saved = now && (now_size != tb_size || memcmp(now, tb_was, tb_size));
    free(bak), free(now);
    return kept && saved;
}

/* Ctrl+S on a map inside an archive asks for a name: the first save, nothing to keep. A doodad deleted and Ctrl+S: the
 * backup is the first save (the map as the data holds it). A unit deleted and Ctrl+S: the backup is the second save.
 * With ed_backup 0 a save leaves the backup as it was. A folder in the backup's place: the save does not happen and
 * the status bar says so. Test-play twice: its copy has no backup. */
static void TB_Step(void) {
    uint32_t size = 0;
    uint8_t *bak;
    switch (te.stage) {
    case 0: if (ed.doc.open) TE_Key(SDLK_s, KMOD_LCTRL), te.stage++; break;
    case 1: if (TE_Find(tb_editions[tb_ed].save_as)) TE_Key(SDLK_a, KMOD_LCTRL), te.stage++; break;
    case 2: TE_Type("Maps\\Backup\\"), te.stage++; break;
    case 3: TE_Type(tb_editions[tb_ed].saved + strlen("Maps\\Backup\\")), te.stage++; break;
    case 4: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 5:
        if (ed.dialog != DLG_NONE || strcmp(ed.doc.path, tb_editions[tb_ed].saved)) break;
        T_ASSERT(TE_SameAs(tb_editions[tb_ed].saved, tb_editions[tb_ed].map));
        bak = TB_Bak(tb_editions[tb_ed].saved, &size);
        T_NULL(bak);
        free(bak);
        TB_Keep();
        Ed_Delete(LAYER_DOODADS, 0);
        TE_Key(SDLK_s, KMOD_LCTRL), te.stage++;
        break;
    case 6:
        if (Ed_Dirty()) break;
        T_ASSERT(TB_BackedUp());
        TB_Keep();
        Ed_Delete(LAYER_UNITS, 0);
        TE_Key(SDLK_s, KMOD_LCTRL), te.stage++;
        break;
    case 7:
        if (Ed_Dirty()) break;
        T_ASSERT(TB_BackedUp());
        Cvar_Set("ed_backup", "0");
        Ed_Delete(LAYER_UNITS, 0);
        TE_Key(SDLK_s, KMOD_LCTRL), te.stage++;
        break;
    case 8:
        if (Ed_Dirty()) break;
        T_ASSERT(TB_BackedUp()); /* still the file of before the second changed save */
        Cvar_Set("ed_backup", "1");
        T_EQ(remove(TB_BakPath(tb_editions[tb_ed].saved)), 0);
        T_EQ(tb_mkdir(TB_BakPath(tb_editions[tb_ed].saved)), 0);
        TB_Keep();
        Ed_Delete(LAYER_UNITS, 0);
        TE_Key(SDLK_s, KMOD_LCTRL), te.stage++, te.wait = 2;
        break;
    case 9:
        /* the status bar's text, by its string: the scratch home's path is longer than the hand keeps of a text */
        T_ASSERT(Ed_Dirty() && TE_Drawn(tb_editions[tb_ed].error));
        T_ASSERT(strstr(ed.status, tb_editions[tb_ed].error) && strstr(ed.status, ED_BACKUP_EXT));
        bak = TE_ReadSaved(tb_editions[tb_ed].saved, &size);
        T_ASSERT(bak && size == tb_size && !memcmp(bak, tb_was, size)); /* the map's file was not touched */
        free(bak);
        T_EQ(tb_rmdir(TB_BakPath(tb_editions[tb_ed].saved)), 0);
        TE_Key(SDLK_F9, KMOD_LCTRL), te.stage++;
        break;
    case 10: if (te.starts == 1) TE_Key(SDLK_F9, KMOD_LCTRL), te.stage++; break;
    case 11:
        if (te.starts != 2) break;
        bak = TB_Bak(tb_editions[tb_ed].test, &size);
        T_NULL(bak);
        free(bak);
        TE_Key(SDLK_s, KMOD_LCTRL), te.stage++;
        break;
    case 12: if (!Ed_Dirty()) TE_Key(SDLK_q, KMOD_LCTRL), te.stage++; break;
    }
}

TEST(editor, a_save_keeps_the_file_it_replaces_as_a_backup) {
    FOR_LOOP(e, sizeof(tb_editions) / sizeof(*tb_editions)) {
        tb_ed = e;
        TE_Begin(TB_Step);
        Cvar_Set("fs_expansion", tb_editions[e].expansion);
        TE_RemoveSaved(tb_editions[e].saved), TE_RemoveSaved(tb_editions[e].test);
        remove(TB_BakPath(tb_editions[e].saved)), tb_rmdir(TB_BakPath(tb_editions[e].saved));
        TE_Run(tb_editions[e].map);
        T_EQ(te.stage, 13u);
        T_ASSERT(TB_BackedUp()); /* the last save, after the folder was gone, kept the file of before it */
        TE_RemoveSaved(tb_editions[e].saved), TE_RemoveSaved(tb_editions[e].test);
        remove(TB_BakPath(tb_editions[e].saved));
    }
    free(tb_was), tb_was = NULL;
    Cvar_Set("fs_expansion", "0");
}
