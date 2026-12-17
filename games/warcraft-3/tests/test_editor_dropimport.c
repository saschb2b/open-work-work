/*
 * test_editor_dropimport.c - files dropped onto the editor's window (games/warcraft-3/editor/ed_dropfile.c,
 * docs/editor/drop-import.md) with test_editor.h's hand, on the generated launch map: SDL's drop of three files
 * (SDL_DROPBEGIN, three SDL_DROPFILE, SDL_DROPCOMPLETE) imports all three under war3mapImported\ as one entry of the
 * history, so one Ctrl+Z takes the three back and one Ctrl+Y brings them again; with no map open a dropped file is
 * refused with a line in the log and the status bar.
 */
#include <stdio.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_dropfile.h"
#include "games/warcraft-3/common/w3_imports.h"

#define TD_FILES 3 // files the drop carries

static cstring_t const td_names[TD_FILES] = { "BTNDropA.blp", "DropB.mdx", "DropC.wav" };
static PATHSTR td_disk[TD_FILES];

/* How many of the dropped files the map holds, each under war3mapImported\ with its war3map.imp entry. */
static uint32_t TD_Held(void) {
    impFile_t const *imp = W3_Imports(&ed.doc.map);
    uint32_t n = 0;
    FOR_LOOP(i, TD_FILES) {
        char path[W3_IMPORT_PATH], name[W3_IMPORT_PATH];
        bool listed = false;
        snprintf(path, sizeof(path), "%s%s", W3_IMPORT_DIR, td_names[i]);
        FOR_LOOP(k, imp ? ARRAY_COUNT(imp->files) : 0) listed |= (W3_ImportName(&imp->files[k], name, sizeof(name)), !strcasecmp(name, path));
        n += listed && W3Map_Find(&ed.doc.map, path);
    }
    return n;
}

/* sdl2-compat crashes polling a pushed SDL_DROPFILE. Hand the editor the event as the host does and release
 * the file name immediately, so a batch must still keep its own copies until SDL_DROPCOMPLETE. */
void TE_Drop(SDL_EventType type, cstring_t file) {
    SDL_Event e = { .drop = { .type = type, .file = file ? SDL_strdup(file) : NULL } };
    te.ex.Event(&e);
    SDL_free(e.drop.file);
}

static void TD_Step(void) {
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        T_EQ(TD_Held(), 0u);
        TE_Drop(SDL_DROPBEGIN, NULL);
        FOR_LOOP(i, TD_FILES) TE_Drop(SDL_DROPFILE, td_disk[i]);
        TE_Drop(SDL_DROPCOMPLETE, NULL);
        te.wait = 1, te.stage++;
        break;
    case 1:
        T_EQ(TD_Held(), (uint32_t)TD_FILES);
        T_EQ(ed.doc.count, 1u); /* the drop is one entry of the history */
        TE_Key(SDLK_z, KMOD_CTRL);
        te.wait = 1, te.stage++;
        break;
    case 2:
        T_EQ(TD_Held(), 0u); /* one Undo took all three back */
        TE_Key(SDLK_y, KMOD_CTRL);
        te.wait = 1, te.stage++;
        break;
    case 3:
        T_EQ(TD_Held(), (uint32_t)TD_FILES);
        TE_Close(), te.stage++;
        break;
    case 4: if (TE_Click("Nein-R")) te.stage++; break; /* quit without saving the imports */
    }
}

TEST(editor_dropimport, three_dropped_files_are_one_undo_step) {
    FOR_LOOP(i, TD_FILES) {
        snprintf(td_disk[i], sizeof(td_disk[i]), "%s", Test_TempPath(td_names[i]));
        FILE *f = fopen(td_disk[i], "wb");
        T_NOT_NULL(f);
        if (f) fprintf(f, "dropped file %u", i), fclose(f);
    }
    TE_Begin(TD_Step);
    TE_Run("Maps\\Launch-generated.w3m");
    T_EQ(te.stage, 5u);
    FOR_LOOP(i, TD_FILES) remove(td_disk[i]);
}

TEST(editor_dropimport, a_file_dropped_without_a_map_is_refused) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    T_ASSERT(ex.Init(NULL));
    T_ASSERT(!ed.doc.open);
    Ed_DropFiles((cstring_t[]){ "Sound\\Fixture\\Horn.wav" }, 1);
    T_STREQ(ed.status, ED_DROP_NOMAP);
    ex.Shutdown();
}
