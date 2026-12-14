/*
 * ed_import_files.c - Import Files, Export All Files and a dropped folder (ed_import_files.h,
 * docs/editor/import-manager.md). World Editor 1.29.2's Import Files asks Windows' dialog for several files of one
 * folder and puts each under war3mapImported\; here the [StringDialog] asks for the folder, its own files join as
 * World Editor puts them, and a subfolder's keep their path below it, which is how a model pack ships the textures
 * its models name. Export All writes each file at its archive path, so files of two folders with one name cannot
 * write over each other and the folder imports back to the same paths. Entries are taken by name, so the list's
 * order does not hang on the file system's.
 */
#include "ed_import_files.h"
#include "ed_batch.h"
#include "ed_import.h"
#include "ed_ownstr.h"

#define ED_IMF_DEPTH 8 // folder levels below the chosen one that are entered; a deeper one is logged and left out,
                       // so a link that leads back up cannot walk forever

/* The texts beyond World Editor's: what joined of a folder, what was written of Export All. */
typedef enum { IF_FOLDER, IF_EXPORTED, IF_COUNT } edImfText_t;

/* An entry of a disk folder, the module's copies: its disk path, its name, whether it is a folder. */
typedef struct {
    char *disk, *name;
    bool dir;
} edImfEntry_t;

/* One folder's entries, as FS_ForEachDiskEntry gave them, sorted before they are taken. */
typedef struct {
    ARRAY(edImfEntry_t, list);
} edImfList_t;

static cstring_t const ed_imf_keys[IF_COUNT] = {
    [IF_FOLDER] = "OWWSTRING_IM_FOLDERDONE",
    [IF_EXPORTED] = "OWWSTRING_IM_EXPORTDONE",
};

static char ed_imf_text[IF_COUNT][ED_MAX_STRING];

void Ed_ImportFilesLoad(void) { Ed_OwnStrings(ed_imf_keys, IF_COUNT, ed_imf_text); }

/* FS_ForEachDiskEntry's callback: the entry copied into the list; one that is neither file nor folder is logged. */
static void Ed_ImfAdd(cstring_t name, cstring_t path, bool dir, bool file, void *user) {
    edImfList_t *l = user;
    if (!dir && !file) return (void)fprintf(stderr, "editor: %s is neither a file nor a folder; not imported\n", path);
    edImfEntry_t *grown = realloc(l->list, (ARRAY_COUNT(l->list) + 1) * sizeof(*grown));
    char *disk = grown ? strdup(path) : NULL, *kept = disk ? strdup(name) : NULL;
    if (grown) l->list = grown;
    if (!kept) return (void)fprintf(stderr, "editor: out of memory listing %s; not imported\n", path), free(disk);
    l->list[ARRAY_COUNT(l->list)++] = (edImfEntry_t){ disk, kept, dir };
}

static int Ed_ImfOrder(void const *a, void const *b) {
    return strcasecmp(((edImfEntry_t const *)a)->name, ((edImfEntry_t const *)b)->name);
}

/* A listed folder's entries by name: files join at rel\name (under war3mapImported\ at the top, rel empty), folders
 * are entered; a hidden entry (.git, .DS_Store) is left out, logged. The list is freed. */
static uint32_t Ed_ImfTake(edImfList_t *l, cstring_t rel, uint32_t depth, uint32_t *tried) {
    uint32_t done = 0;
    if (!IS_ARRAY_EMPTY(l->list)) qsort(l->list, ARRAY_COUNT(l->list), sizeof(*l->list), Ed_ImfOrder);
    FOR_EACH_ARRAY(edImfEntry_t, e, l->list) {
        char path[2 * W3_IMPORT_PATH]; /* cut short it is still longer than an archive path: Ed_ImportDisk refuses it */
        edImfList_t sub = { 0 };
        if (snprintf(path, sizeof(path), "%s%s%s", rel, *rel ? "\\" : "", e->name) >= (int)sizeof(path))
            fprintf(stderr, "editor: %s is too deep for an archive path\n", e->disk);
        if (e->name[0] == '.') fprintf(stderr, "editor: %s is hidden; not imported\n", e->disk);
        else if (e->dir && depth >= ED_IMF_DEPTH) fprintf(stderr, "editor: %s is %u folders deep; not imported\n", e->disk, depth + 1);
        else if (e->dir && ed.ei.FS_ForEachDiskEntry(e->disk, Ed_ImfAdd, &sub)) done += Ed_ImfTake(&sub, path, depth + 1, tried);
        else if (e->dir) fprintf(stderr, "editor: the folder %s does not open; not imported\n", e->disk);
        else (*tried)++, done += Ed_ImportDisk(e->disk, *rel ? path : NULL);
        free(e->disk), free(e->name);
    }
    free(l->list);
    return done;
}

uint32_t Ed_ImportTree(cstring_t disk, uint32_t *tried) {
    edImfList_t l = { 0 };
    if (ed.ei.FS_ForEachDiskEntry(disk, Ed_ImfAdd, &l)) return Ed_ImfTake(&l, "", 0, tried);
    return (*tried)++, Ed_ImportDisk(disk, NULL);
}

/* A count of a folder's files on the status bar and in the log, in the editor's words. */
static void Ed_ImfSay(edImfText_t t, uint32_t done, uint32_t count, cstring_t dir) {
    Ed_ModFormat(ed.status, sizeof(ed.status), ed_imf_text[t], (edArg_t[]){ { 'd', done, NULL }, { 'd', count, NULL }, { 's', 0, dir } }, 3);
    fprintf(stderr, "editor: %s\n", ed.status);
}

bool Ed_ImportFolder(cstring_t dir) {
    uint32_t tried = 0;
    Ed_BatchBegin();
    uint32_t const done = Ed_ImportTree(dir, &tried);
    Ed_BatchClose();
    if (done == tried) Ed_ImfSay(IF_FOLDER, done, tried, dir); /* else a refusal's error stays on the status bar */
    return done > 0;
}

bool Ed_ImportExportAll(cstring_t dir) {
    uint32_t done = 0;
    uint32_t const count = Ed_ImportCount();
    FOR_LOOP(i, count) {
        char name[W3_IMPORT_PATH], disk[2 * MAX_PATHLEN];
        Ed_ImportPath(i, name, sizeof(name));
        if (snprintf(disk, sizeof(disk), "%s/%s", dir, name) >= (int)sizeof(disk)) {
            fprintf(stderr, "editor: %s/%s is too long a path; not exported\n", dir, name);
            continue;
        }
        for (char *c = disk + strlen(dir); *c; c++)
            if (*c == '\\') *c = '/';
        char *const slash = strrchr(disk, '/');
        *slash = '\0';
        bool const made = ed.ei.FS_CreateDirectoryPath(disk);
        *slash = '/';
        if (!made) fprintf(stderr, "editor: the folder for %s cannot be made\n", disk);
        done += Ed_ImportWrite(i, disk);
    }
    if (done == count) Ed_ImfSay(IF_EXPORTED, done, count, dir);
    return done == count;
}
