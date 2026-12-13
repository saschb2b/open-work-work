/*
 * test_editor_assets.c - the open map's files read before the game data (games/warcraft-3/editor/ed_assets.c,
 * docs/editor/imported-assets.md), in each edition. Maps\Editor\Imported.w3m and .w3x are the pathing maps
 * (test_editor_models.c describes them) with two imports (tools: game.mk's maptool -imports): Post.mdx under the custom
 * path Doodads\Test\Flower.mdx, the model doodad XNon's row names and the editor data lacks, and Horn.wav under
 * war3mapImported\, which the data has only as Sound\Fixture\Horn.wav. XNon draws the imported model, not World
 * Editor's InvalidModel; the mixer's reader and the scoped name the renderer tries first read the map's bytes; on the
 * plain pathing map an import, a replacement, a move, its undo and a delete each change what XNon draws at once, the
 * delete with InvalidModel logged; a closed map's files are read no longer.
 */
#include <stdlib.h>
#include <string.h>
#include <unistd.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_models.h"
#include "games/warcraft-3/editor/ed_filecmd.h"
#include "games/warcraft-3/common/w3_imports.h"

#define TA_XNON 4u                                   /* XNon's index in the pathing maps' war3map.doo */
#define TA_MODEL "Doodads\\Test\\Flower.mdx"         /* XNon's model, which only an import gives */
#define TA_MOVED "war3mapImported\\Flower.mdx"       /* where a move without the custom path puts it */
#define TA_SOUND "war3mapImported\\Horn.wav"         /* the imported sound's archive path */
#define TA_INVALID "Objects\\Test\\InvalidModel.mdl" /* [WorldEditArt]'s InvalidModel in both editions' fixture */
#define TA_LOG 65536 // bytes of the editor's log a step reads back: a delete writes a few lines

static struct {
    cstring_t expansion, imported, pathing;
} const ta_editions[] = {
    { "0", "Maps\\Editor\\Imported.w3m", TE_PATHING },
    { "1", "Maps\\Editor\\Imported.w3x", TE_PATHING_TFT },
};

/* The mixer's stand-in for the host's FS_Changed (cl_editor.c): test_commands links no sound library
 * (test_editor_sound.c). The editor's tests hand FS_Changed test_editor.c's TE_FileChanged instead. */
void S_ForgetFile(cstring_t path) { (void)path; }

/* The model XNon draws now, resolved again where an edit let the models go; empty for a marker. */
static cstring_t TA_Shown(void) {
    edModel_t const *m = Ed_RecordModel(LAYER_DOODADS, TA_XNON);
    return m && m->model ? TE_ModelName(m->model) : "";
}

/* How often the stand-in renderer loaded a model by that name. */
static uint32_t TA_Loads(cstring_t name) {
    FOR_LOOP(i, te.num_models) if (!strcmp(te.models[i], name)) return te.loads[i];
    return 0;
}

/* Whether a read of name through the engine's file system gives exactly the open map's file of path. */
static bool TA_ReadsMapFile(cstring_t name, cstring_t path) {
    w3MapFile_t const *f = W3Map_Find(&ed.doc.map, path);
    void *buf;
    int const n = FS_ReadFileQ3(name, &buf);
    bool const same = f && n == (int)ARRAY_COUNT(f->bytes) && !memcmp(buf, f->bytes, (size_t)n);
    if (n >= 0) FS_FreeFile(buf);
    return same;
}

/* The war3map.imp entry of an archive path (the codec map lists files of its own); -1 for none. */
static int32_t TA_Entry(cstring_t path) {
    impFile_t const *imp = W3_Imports(&ed.doc.map);
    char name[W3_IMPORT_PATH];
    FOR_LOOP(i, imp ? ARRAY_COUNT(imp->files) : 0) {
        W3_ImportName(&imp->files[i], name, sizeof(name));
        if (!strcasecmp(name, path)) return (int32_t)i;
    }
    return -1;
}

/* One edit of whole files, as the Import Manager makes it: the named files before and after. */
static void TA_Import(cstring_t path, cstring_t data) {
    void *buf;
    int const n = FS_ReadFileQ3(data, &buf);
    T_ASSERT(n > 0);
    if (n <= 0) return;
    T_ASSERT(Ed_FilesBegin((cstring_t[]){ "war3map.imp", path }, 2));
    T_EQ(W3_ImportAdd(&ed.doc.map, path, true, buf, (uint32_t)n), W3_IMP_OK);
    Ed_FilesEnd(S_MENU_IMPORTMANAGER);
    FS_FreeFile(buf);
}

TEST(editor_assets, draws_and_plays_the_open_maps_imports) {
    FOR_LOOP(e, sizeof(ta_editions) / sizeof(*ta_editions)) {
        PATHSTR scoped;
        TE_Begin(NULL);
        Cvar_Set("fs_expansion", ta_editions[e].expansion);
        editorExport_t const ex = GetEditorAPI(&te_import);
        T_ASSERT(ex.Init(ta_editions[e].imported));
        T_STREQ(TA_Shown(), TA_MODEL);
        T_ASSERT(re.GetModelInfo(Ed_RecordModel(LAYER_DOODADS, TA_XNON)->model, &(modelInfo_t){ 0 }));
        /* the mixer reads a file the Sound Editor's Play names through FS_ReadFile (S_ReadAudioFile) */
        T_ASSERT(TA_ReadsMapFile(TA_SOUND, TA_SOUND) && FS_FileExists(TA_SOUND));
        /* the renderer's first try for a file of the registered map: its name below the map's own */
        snprintf(scoped, sizeof(scoped), "%s\\%s", ta_editions[e].imported, TA_MODEL);
        T_ASSERT(TA_ReadsMapFile(scoped, TA_MODEL));
        T_ASSERT(te.forgets >= 2); /* the map's files were let go by name as it came */
        ex.Shutdown();
        T_ASSERT(!FS_FileExists(TA_SOUND) && !FS_FileExists(TA_MODEL));
    }
    Cvar_Set("fs_expansion", "0");
}

/* The map's editor log while a step runs: stderr into a file, read back into out. */
static int ta_saved = -1;
static void TA_LogBegin(void) {
    fflush(stderr);
    ta_saved = dup(fileno(stderr));
    T_ASSERT(ta_saved >= 0 && freopen(Test_TempPath("editor-assets.log"), "w", stderr));
}
static void TA_LogEnd(char *out) {
    FILE *file;
    size_t len = 0;
    fflush(stderr);
    T_ASSERT(dup2(ta_saved, fileno(stderr)) >= 0);
    close(ta_saved);
    if ((file = fopen(Test_TempPath("editor-assets.log"), "r"))) len = fread(out, 1, TA_LOG - 1, file), fclose(file);
    out[len] = '\0';
}

TEST(editor_assets, an_import_draws_at_once_and_its_delete_falls_back) {
    static char log[TA_LOG];
    FOR_LOOP(e, sizeof(ta_editions) / sizeof(*ta_editions)) {
        TE_Begin(NULL);
        Cvar_Set("fs_expansion", ta_editions[e].expansion);
        editorExport_t const ex = GetEditorAPI(&te_import);
        T_ASSERT(ex.Init(ta_editions[e].pathing));
        T_STREQ(TA_Shown(), TA_INVALID);
        /* imported under XNon's path: the next frame draws it */
        TA_Import(TA_MODEL, "Doodads\\Test\\Post.mdx");
        T_STREQ(TA_Shown(), TA_MODEL);
        T_ASSERT(re.GetModelInfo(Ed_RecordModel(LAYER_DOODADS, TA_XNON)->model, &(modelInfo_t){ 0 }));
        T_ASSERT(TA_ReadsMapFile(TA_MODEL, TA_MODEL));
        /* other bytes under the same path: loaded again, the new bytes read */
        uint32_t const loads = TA_Loads(TA_MODEL);
        void *wall;
        int const n = FS_ReadFileQ3("Doodads\\Test\\Wall0.mdx", &wall);
        T_ASSERT(n > 0 && Ed_FilesBegin((cstring_t[]){ TA_MODEL }, 1));
        w3MapFile_t *f = W3Map_Find(&ed.doc.map, TA_MODEL);
        uint8_t *bytes = n > 0 ? malloc((size_t)n) : NULL;
        T_ASSERT(f && bytes);
        if (f && bytes) memcpy(bytes, wall, (size_t)n), free(f->bytes), f->bytes = bytes, ARRAY_COUNT(f->bytes) = (uint32_t)n;
        Ed_FilesEnd(S_MENU_IMPORTMANAGER);
        if (n > 0) FS_FreeFile(wall);
        T_STREQ(TA_Shown(), TA_MODEL);
        T_EQ(TA_Loads(TA_MODEL), loads + 1);
        T_ASSERT(TA_ReadsMapFile(TA_MODEL, TA_MODEL));
        /* moved below war3mapImported\: XNon's path is the data's again, which lacks it; Undo brings it back */
        int32_t const entry = TA_Entry(TA_MODEL);
        T_ASSERT(entry >= 0 && Ed_FilesBegin((cstring_t[]){ "war3map.imp", TA_MODEL, TA_MOVED }, 3));
        T_EQ(W3_ImportMove(&ed.doc.map, (uint32_t)entry, "Flower.mdx", false), W3_IMP_OK);
        Ed_FilesEnd(S_MENU_IMPORTMANAGER);
        T_STREQ(TA_Shown(), TA_INVALID);
        Ed_Undo();
        T_STREQ(TA_Shown(), TA_MODEL);
        /* deleted: InvalidModel stands in again, and the log says so */
        TA_LogBegin();
        T_ASSERT(TA_Entry(TA_MODEL) == entry && Ed_FilesBegin((cstring_t[]){ "war3map.imp", TA_MODEL }, 2));
        W3_ImportRemove(&ed.doc.map, (uint32_t)entry);
        Ed_FilesEnd(S_MENU_IMPORTMANAGER);
        cstring_t const shown = TA_Shown();
        TA_LogEnd(log);
        T_STREQ(shown, TA_INVALID);
        T_ASSERT(strstr(log, "XNon's model") && strstr(log, "InvalidModel stands in"));
        T_ASSERT(!FS_FileExists(TA_MODEL));
        ex.Shutdown();
    }
    Cvar_Set("fs_expansion", "0");
}
