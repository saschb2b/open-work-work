/*
 * test_editor_import.c - the Import Manager (games/warcraft-3/editor/ed_import.c, docs/editor/import-manager.md) with
 * test_editor.h's hand, on the generated launch map of each edition: a file from disk joins the map under
 * war3mapImported\, the list and the info bar show it in World Editor's words, Undo and Redo take it out and back,
 * the saved map holds it and its war3map.imp entry, [ImportDialog] gives it a custom path, Delete asks and removes
 * it, Export writes it to disk, and a file that does not open is refused with World Editor's error. The fixture
 * strings and layout differ per edition and from retail's.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_import.h"

#define TI_TEXTS 8 // texts of the running edition one assertion holds at once
#define TI_STANDARD "war3mapImported\\Horn.wav" /* where the imported file lies without a custom path */
#define TI_CUSTOM "Sound\\Fx\\Horn.wav"         /* the custom path the dialog gives it */

/* An edition: its fs_expansion, its strings' tag, its map, where the test saves it, and its info bar for one file. */
static struct {
    cstring_t expansion;
    char tag;
    cstring_t map, saved, bar;
} const ti_editions[] = {
    { "0", 'R', "Maps\\Launch-generated.w3m", "Maps\\Doc\\Import.w3m", "Dateien-R: 1, zusammen 1 KB" },
    { "1", 'X', "Maps\\Launch-generated.w3x", "Maps\\Doc\\Import.w3x", "1 Dateien-X (1 KB)" },
};

static char const ti_bytes[] = "RIFF....WAVE: not a sound, only the bytes the map must hold after the import";
static uint32_t ti_ed;
static PATHSTR ti_src, ti_out, ti_none; /* the disk file imported, the one exported, one that is not there */
static cstring_t ti_typing;
static char ti_size[32]; /* the dialog's size line */

static cstring_t TI_T(cstring_t text) {
    static char out[TI_TEXTS][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, ti_editions[ti_ed].tag, out[next++ % TI_TEXTS], ED_MAX_STRING);
}

static impEntry_t const *TI_Entry(void) {
    impFile_t const *imp = W3_Imports(&ed.doc.map);
    return imp && ARRAY_COUNT(imp->files) == 1 ? &imp->files[0] : NULL;
}

/* Whether the map holds the imported bytes at an archive path. */
static bool TI_Holds(w3MapDoc_t *doc, cstring_t name) {
    w3MapFile_t const *f = W3Map_Find(doc, name);
    return f && ARRAY_COUNT(f->bytes) == sizeof(ti_bytes) - 1 && !memcmp(f->bytes, ti_bytes, sizeof(ti_bytes) - 1);
}

/* The map as saved, read back through the map document's reader: its list has the one file under the standard path
 * and the archive holds its bytes. */
static void TI_SavedHoldsIt(void) {
    w3MapDoc_t doc;
    char err[160];
    uint32_t size = 0;
    uint8_t *saved = TE_ReadSaved(ti_editions[ti_ed].saved, &size);
    T_ASSERT(saved && W3Map_Open(&doc, saved, size, err, sizeof(err)));
    if (!saved) return;
    W3Map_Decode(&doc);
    impFile_t const *imp = W3_Imports(&doc);
    T_ASSERT(imp && ARRAY_COUNT(imp->files) == 1);
    if (imp && ARRAY_COUNT(imp->files) == 1) {
        T_EQ(imp->files[0].flags, W3_IMP_STANDARD);
        T_STREQ(imp->files[0].path, "Horn.wav");
    }
    T_ASSERT(TI_Holds(&doc, TI_STANDARD));
    W3Map_Free(&doc), free(saved);
}

static bool TI_OnDisk(cstring_t path) {
    char got[sizeof(ti_bytes)];
    FILE *f = fopen(path, "rb");
    size_t const n = f ? fread(got, 1, sizeof(got), f) : 0;
    if (f) fclose(f);
    return n == sizeof(ti_bytes) - 1 && !memcmp(got, ti_bytes, n);
}

/* A module window has File and Edit menus of its own under the shell's: the click goes to the text drawn below the
 * toolbar. */
bool TE_ClickModule(cstring_t label) {
    FOR_LOOP(i, te.num_texts) {
        struct nk_rect const r = te.texts[i].rect;
        if (strcmp(te.texts[i].text, label) || r.y < ED_MENU_H + ED_TOOLBAR_H) continue;
        TE_Down(r.x + r.w / 2, r.y + r.h / 2);
        return te.release = true;
    }
    return false;
}

/* A menu of the module's window, then one of its items: two steps. */
static bool TI_Menu(cstring_t menu, cstring_t item, uint32_t first) {
    if (te.stage == first && TE_ClickModule(TI_T(menu))) te.stage++;
    else if (te.stage == first + 1 && TE_Click(TI_T(item))) te.stage++;
    return te.stage == first + 2;
}

static void TI_Step(void) {
    switch (te.stage) {
    case 0: if (ed.doc.open) TE_Key(SDLK_F12, 0), te.stage++; break;
    case 1:
        if (!TE_Find(TI_T("Import-Verwalter-#"))) break;
        T_EQ(Ed_ImportCount(), 0u);
        T_ASSERT(TE_Find(TI_T("Name-#")) && TE_Find(TI_T("Art-#")) && TE_Find(TI_T("KB-#")) && TE_Find(TI_T("Ganzer Pfad-#")));
        te.stage++;
        break;
    case 2: case 3: TI_Menu("Datei-#", "Datei holen-#", 2); break;
    case 4: if (ed.dialog == DLG_MODULE) ti_typing = ti_src, te.stage++; break;
    case 5: if (TE_TypeLines(&ti_typing)) TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 6:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(TI_Entry() && TI_Entry()->flags == W3_IMP_STANDARD && !strcmp(TI_Entry()->path, "Horn.wav"));
        T_ASSERT(TI_Holds(&ed.doc.map, TI_STANDARD) && Ed_Dirty());
        te.stage++;
        break;
    case 7: /* the next frame draws the list with the file */
        T_ASSERT(TE_Find("Horn.wav") && TE_Find(TI_T("Klang-#")) && TE_Find(TI_STANDARD));
        T_ASSERT(TE_Find(ti_editions[ti_ed].bar));
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 8:
        T_EQ(Ed_ImportCount(), 0u);
        T_ASSERT(!W3Map_Find(&ed.doc.map, TI_STANDARD) && !TE_Find("Horn.wav"));
        TE_Key(SDLK_y, KMOD_LCTRL), te.stage++;
        break;
    case 9:
        T_ASSERT(TI_Entry() && TI_Holds(&ed.doc.map, TI_STANDARD));
        T_ASSERT(Ed_SaveAs(ti_editions[ti_ed].saved) && !Ed_Dirty());
        TI_SavedHoldsIt();
        if (TE_Click("Horn.wav")) te.stage++;
        break;
    case 10: TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 11:
        if (ed.dialog != DLG_MODULE || !TE_Find(TI_T("Eigenschaften der geholten Datei-#"))) break;
        snprintf(ti_size, sizeof(ti_size), "%u Bytes-%c", (unsigned)sizeof(ti_bytes) - 1, ti_editions[ti_ed].tag);
        T_ASSERT(TE_Find(ti_size) && TE_Find(TI_T("Benutzt-#:")) && TE_Find("0"));
        T_ASSERT(TE_Find(TI_STANDARD) != NULL); /* the path, which is typed in once "use custom path" is ticked */
        if (TE_Click(TI_T("Eigenen Pfad nehmen-#"))) te.stage++;
        break;
    case 12: te.stage++; break; /* the field takes the keyboard */
    case 13: TE_Key(SDLK_a, KMOD_LCTRL), ti_typing = TI_CUSTOM, te.stage++; break;
    case 14: if (TE_TypeLines(&ti_typing)) TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 15:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(TI_Entry() && TI_Entry()->flags == W3_IMP_CUSTOM && !strcmp(TI_Entry()->path, TI_CUSTOM));
        T_ASSERT(TI_Holds(&ed.doc.map, TI_CUSTOM) && !W3Map_Find(&ed.doc.map, TI_STANDARD));
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 16:
        T_ASSERT(TI_Entry() && TI_Entry()->flags == W3_IMP_STANDARD && !strcmp(TI_Entry()->path, "Horn.wav"));
        T_ASSERT(TI_Holds(&ed.doc.map, TI_STANDARD) && !W3Map_Find(&ed.doc.map, TI_CUSTOM));
        if (TE_Click("Horn.wav")) te.stage++;
        break;
    case 17: TE_Key(SDLK_DELETE, 0), te.stage++; break;
    case 18:
        if (ed.dialog != DLG_MODULE) break;
        if (!TE_Find(TI_T(ti_ed ? "Geholte Datei-# '" TI_STANDARD "' entfernen?" : "Die geholte Datei '" TI_STANDARD "' entfernen-#?"))) break;
        T_ASSERT(TI_Entry() != NULL); /* asked, nothing removed yet */
        if (TE_Click(TI_T("Ja-#"))) te.stage++;
        break;
    case 19:
        if (ed.dialog != DLG_NONE) break;
        T_EQ(Ed_ImportCount(), 0u);
        T_ASSERT(!W3Map_Find(&ed.doc.map, TI_STANDARD));
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 20:
        T_ASSERT(TI_Entry() && TI_Holds(&ed.doc.map, TI_STANDARD));
        if (TE_Click("Horn.wav")) te.stage++;
        break;
    case 21: case 22: TI_Menu("Datei-#", "Datei ablegen-#", 21); break;
    case 23: if (ed.dialog == DLG_MODULE && TE_Find(TI_T("Datei ablegen als-#"))) ti_typing = ti_out, te.stage++; break;
    case 24: if (TE_TypeLines(&ti_typing)) TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 25:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(TI_OnDisk(ti_out));
        te.stage++;
        break;
    case 26: case 27: TI_Menu("Datei-#", "Datei holen-#", 26); break;
    case 28: if (ed.dialog == DLG_MODULE) ti_typing = ti_none, te.stage++; break;
    case 29: if (TE_TypeLines(&ti_typing)) TE_Key(SDLK_RETURN, 0), te.stage++; break;
    case 30: /* refused in World Editor's words; the dialog stays for another path */
        T_STREQ(ed.status, TI_T(ti_ed ? "Holen-# fehlgeschlagen: Datei geht nicht auf." : "Holen fehlgeschlagen-#: Datei geht nicht auf."));
        T_ASSERT(ed.dialog == DLG_MODULE && Ed_ImportCount() == 1);
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 31:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(Ed_SaveAs(ti_editions[ti_ed].saved));
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor, import_manager_imports_moves_deletes_and_exports_a_file) {
    FOR_LOOP(e, sizeof(ti_editions) / sizeof(*ti_editions)) {
        ti_ed = e;
        TE_Begin(TI_Step);
        Cvar_Set("fs_expansion", ti_editions[e].expansion);
        /* the home's path leaves room for a file's name, which GCC's format-truncation check wants shown */
        T_ASSERT(snprintf(ti_src, sizeof(ti_src), "%s/Horn.wav", te.home) < (int)sizeof(ti_src));
        T_ASSERT(snprintf(ti_out, sizeof(ti_out), "%s/exported.bin", te.home) < (int)sizeof(ti_out));
        T_ASSERT(snprintf(ti_none, sizeof(ti_none), "%s/nothing.wav", te.home) < (int)sizeof(ti_none));
        FILE *f = fopen(ti_src, "wb");
        T_NOT_NULL(f);
        if (f) {
            T_EQ(fwrite(ti_bytes, 1, sizeof(ti_bytes) - 1, f), sizeof(ti_bytes) - 1);
            fclose(f);
        }
        remove(ti_out);
        TE_Run(ti_editions[e].map);
        T_EQ(te.stage, 32u);
        TI_SavedHoldsIt();
        TE_RemoveSaved(ti_editions[e].saved);
        remove(ti_src), remove(ti_out);
    }
    Cvar_Set("fs_expansion", "0");
}

/* The map-file operations under the window (w3_imports.c): a path taken twice and one too long are refused and
 * change nothing, a custom path is kept whole, and the uses of a path are the map's sounds that name it. */
TEST(editor, imports_refuse_a_taken_or_overlong_path) {
    char long_name[W3_IMPORT_PATH + 8], name[W3_IMPORT_PATH];
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    T_ASSERT(ex.Init("Maps\\Launch-generated.w3m"));
    w3MapDoc_t *doc = &ed.doc.map;
    memset(long_name, 'a', sizeof(long_name) - 1), long_name[sizeof(long_name) - 1] = '\0';
    T_EQ(W3_ImportAdd(doc, "A.blp", false, (uint8_t const *)"one", 3), W3_IMP_OK);
    T_EQ(W3_ImportAdd(doc, "a.BLP", false, (uint8_t const *)"two", 3), W3_IMP_EXISTS);
    T_EQ(W3_ImportAdd(doc, long_name, false, (uint8_t const *)"two", 3), W3_IMP_TOO_LONG);
    T_EQ(W3_ImportAdd(doc, "", true, (uint8_t const *)"two", 3), W3_IMP_TOO_LONG);
    T_EQ(W3_ImportAdd(doc, "war3map.j", true, (uint8_t const *)"two", 3), W3_IMP_EXISTS); /* never over a map file */
    T_EQ(W3_ImportAdd(doc, "Units/Own/B.mdx", true, (uint8_t const *)"three", 5), W3_IMP_OK);
    T_EQ(Ed_ImportCount(), 2u);
    W3_ImportName(&W3_Imports(doc)->files[1], name, sizeof(name));
    T_STREQ(name, "Units\\Own\\B.mdx"); /* a slash typed is the archive's backslash */
    T_EQ(W3_ImportMove(doc, 1, "A.blp", false), W3_IMP_EXISTS);
    T_EQ(W3_ImportMove(doc, 0, "a.blp", false), W3_IMP_OK); /* its own path in other letters */
    T_EQ(W3_ImportUses(doc, "Units\\Own\\B.mdx"), 0u);
    W3_ImportRemove(doc, 0);
    T_EQ(Ed_ImportCount(), 1u);
    T_ASSERT(!W3Map_Find(doc, "war3mapImported\\a.blp") && W3Map_Find(doc, "Units\\Own\\B.mdx"));
    ex.Shutdown();
}
