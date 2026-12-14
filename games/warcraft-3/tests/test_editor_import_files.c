/*
 * test_editor_import_files.c - the Import Manager's Import Files, Replace File and Export All Files
 * (games/warcraft-3/editor/ed_import_files.c, docs/editor/import-manager.md) and a dropped folder
 * (docs/editor/drop-import.md), with test_editor.h's hand on the generated launch map of each edition. A folder of two
 * files and a subfolder joins as one edit: its own files under war3mapImported\, the subfolder's under their path below
 * the folder; Undo takes all three back and the same folder dropped onto the window brings them again. Replace File
 * gives the chosen file a disk file's bytes under its path, Undo gives the old ones back, and Export All writes every
 * file at its archive path below the chosen folder, the folders made.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_dropfile.h"
#include "games/warcraft-3/editor/ed_import.h"

#define TF_TEXTS 8 // texts of the running edition one assertion holds at once
#define TF_FILES 3 // files in the folder and its subfolder

/* An edition: its fs_expansion, its strings' tag and its map. */
static struct {
    cstring_t expansion;
    char tag;
    cstring_t map;
} const tf_editions[] = {
    { "0", 'R', "Maps\\Launch-generated.w3m" },
    { "1", 'X', "Maps\\Launch-generated.w3x" },
};

/* The folder's files: below the folder on disk, where they join the map, their bytes. */
static struct {
    cstring_t disk, archive, bytes;
} const tf_files[TF_FILES] = {
    { "Top.blp", "war3mapImported\\Top.blp", "top picture" },
    { "Skin.mdx", "war3mapImported\\Skin.mdx", "skin model" },
    { "Textures/Inner.blp", "Textures\\Inner.blp", "inner picture" },
};

static char const tf_new[] = "the replacing bytes";
static uint32_t tf_ed;
static PATHSTR tf_pack, tf_out, tf_repl; /* the folder imported, the one exported to, the replacing file */
static cstring_t tf_typing;
static char tf_line[2 * MAX_PATHLEN];

static cstring_t TF_T(cstring_t text) {
    static char out[TF_TEXTS][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tf_editions[tf_ed].tag, out[next++ % TF_TEXTS], ED_MAX_STRING);
}

static bool TF_Bytes(uint8_t const *got, uint32_t n, cstring_t want) { return n == strlen(want) && !memcmp(got, want, n); }

/* Whether the map holds a file at its archive path with these bytes and war3map.imp lists it with this flag. */
static bool TF_Holds(cstring_t archive, cstring_t bytes, uint8_t flags) {
    impFile_t const *imp = W3_Imports(&ed.doc.map);
    w3MapFile_t const *f = W3Map_Find(&ed.doc.map, archive);
    bool listed = false;
    FOR_LOOP(i, imp ? ARRAY_COUNT(imp->files) : 0) {
        char name[W3_IMPORT_PATH];
        W3_ImportName(&imp->files[i], name, sizeof(name));
        listed |= !strcasecmp(name, archive) && imp->files[i].flags == flags;
    }
    return listed && f && TF_Bytes(f->bytes, ARRAY_COUNT(f->bytes), bytes);
}

static bool TF_All(void) {
    bool all = Ed_ImportCount() == TF_FILES;
    FOR_LOOP(i, TF_FILES) all &= TF_Holds(tf_files[i].archive, tf_files[i].bytes, strchr(tf_files[i].disk, '/') ? W3_IMP_CUSTOM : W3_IMP_STANDARD);
    return all;
}

static bool TF_Write(cstring_t path, cstring_t bytes) {
    FILE *f = fopen(path, "wb");
    bool const ok = f && fwrite(bytes, 1, strlen(bytes), f) == strlen(bytes);
    return f && !fclose(f) && ok;
}

/* Whether a disk file holds exactly these bytes. */
static bool TF_OnDisk(cstring_t path, cstring_t bytes) {
    uint8_t got[64];
    FILE *f = fopen(path, "rb");
    size_t const n = f ? fread(got, 1, sizeof(got), f) : 0;
    if (f) fclose(f);
    return TF_Bytes(got, (uint32_t)n, bytes);
}

/* A menu of the module's window, then one of its items: two steps. */
static bool TF_Menu(cstring_t menu, cstring_t item, uint32_t first) {
    if (te.stage == first && TE_ClickModule(TF_T(menu))) te.stage++;
    else if (te.stage == first + 1 && TE_Click(TF_T(item))) te.stage++;
    return te.stage == first + 2;
}

static void TF_Step(void) {
    switch (te.stage) {
    case 0: if (ed.doc.open) TE_Key(SDLK_F12, 0), te.stage++; break;
    case 1: if (TE_Find(TF_T("Import-Verwalter-#"))) te.stage++; break;
    case 2: case 3: TF_Menu("Datei-#", "Dateien holen-#", 2); break;
    case 4: if (ed.dialog == DLG_MODULE && TE_Find(TF_T("Ordner zum Holen-#:"))) tf_typing = tf_pack, te.stage++; break;
    case 5: if (TE_TypeLines(&tf_typing)) TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 6:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(TF_All());
        T_EQ(ed.doc.count, 1u); /* the folder is one entry of the history */
        snprintf(tf_line, sizeof(tf_line), "Imported 3 of 3 files of %s", tf_pack);
        T_STREQ(ed.status, tf_line);
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 7:
        T_EQ(Ed_ImportCount(), 0u); /* one Undo took the three back */
        Ed_DropFiles((cstring_t[]){ tf_pack }, 1);
        T_ASSERT(TF_All()); /* the folder dropped onto the window joins as Import Files puts it */
        T_STREQ(ed.status, "Imported 3 of 3 dropped files");
        te.stage++;
        break;
    case 8: if (TE_Click("Top.blp")) te.stage++; break;
    case 9: case 10: TF_Menu("Bearbeiten-#", "Datei ersetzen-#", 9); break;
    case 11: if (ed.dialog == DLG_MODULE && TE_Find(TF_T("Datei ersetzen-#"))) tf_typing = tf_repl, te.stage++; break;
    case 12: if (TE_TypeLines(&tf_typing)) TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 13:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(TF_Holds(tf_files[0].archive, tf_new, W3_IMP_STANDARD)); /* the bytes are new, the path is kept */
        T_EQ(Ed_ImportCount(), (uint32_t)TF_FILES);
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 14:
        T_ASSERT(TF_All()); /* Undo gave the old bytes back */
        te.stage++;
        break;
    case 15: case 16: TF_Menu("Datei-#", "Alle Dateien ablegen-#", 15); break;
    case 17: if (ed.dialog == DLG_MODULE && TE_Find(TF_T("Zielordner zum Ablegen-#:"))) tf_typing = tf_out, te.stage++; break;
    case 18: if (TE_TypeLines(&tf_typing)) TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 19:
        if (ed.dialog != DLG_NONE) break;
        FOR_LOOP(i, TF_FILES) {
            char path[2 * MAX_PATHLEN];
            snprintf(path, sizeof(path), "%s/%s", tf_out, tf_files[i].archive);
            for (char *c = path; *c; c++)
                if (*c == '\\') *c = '/';
            T_ASSERT(TF_OnDisk(path, tf_files[i].bytes));
        }
        snprintf(tf_line, sizeof(tf_line), "Exported 3 of 3 files to %s", tf_out);
        T_STREQ(ed.status, tf_line);
        TE_Close(), te.stage++;
        break;
    case 20: if (TE_Click(TF_T("Nein-#"))) te.stage++; break; /* quit without saving the imports */
    }
}

TEST(editor_import_files, a_folder_joins_is_replaced_into_and_exported_whole) {
    FOR_LOOP(e, sizeof(tf_editions) / sizeof(*tf_editions)) {
        char path[2 * MAX_PATHLEN];
        tf_ed = e;
        TE_Begin(TF_Step);
        Cvar_Set("fs_expansion", tf_editions[e].expansion);
        snprintf(tf_pack, sizeof(tf_pack), "%s", Test_TempPath(e ? "pack-x" : "pack-r"));
        snprintf(tf_out, sizeof(tf_out), "%s", Test_TempPath(e ? "out-x" : "out-r"));
        snprintf(tf_repl, sizeof(tf_repl), "%s", Test_TempPath("New.blp"));
        snprintf(path, sizeof(path), "%s/Textures", tf_pack);
        T_ASSERT(FS_CreateDirectoryPath(path));
        FOR_LOOP(i, TF_FILES) {
            snprintf(path, sizeof(path), "%s/%s", tf_pack, tf_files[i].disk);
            T_ASSERT(TF_Write(path, tf_files[i].bytes));
        }
        T_ASSERT(TF_Write(tf_repl, tf_new));
        TE_Run(tf_editions[e].map);
        T_EQ(te.stage, 21u);
    }
    Cvar_Set("fs_expansion", "0");
}
