/*
 * test_editor_assetcheck.c - broken asset paths (games/warcraft-3/editor/ed_assetcheck.c, docs/editor/asset-check.md)
 * with test_editor.h's hand, in each edition on the pathing map, whose doodad XNon names a model the data lacks. The
 * map's open reports XNon's InvalidModel in the Console with a link that opens it in the Object Editor. The Footman
 * hXft's icon set to a path nobody has draws red with "(not found)" in the Object Editor, and Check Map Assets lists
 * it with a link and counts it; a dropped icon under that path mends it at once, and a dropped file nothing names is
 * noted, not counted. Model values are looked for as the .mdx the engine reads.
 */
#include <stdio.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_assetcheck.h"
#include "games/warcraft-3/editor/ed_console.h"
#include "games/warcraft-3/editor/ed_dropfile.h"
#include "games/warcraft-3/editor/ed_object.h"
#include "games/warcraft-3/editor/ed_workspace.h"
#include "games/warcraft-3/common/w3_imports.h"

#define TK_HXFT MAKEFOURCC('h', 'X', 'f', 't') /* the pathing fixture's Footman */
#define TK_XNON MAKEFOURCC('X', 'N', 'o', 'n') /* the fixture doodad whose model the data lacks */
#define TK_UICO MAKEFOURCC('u', 'i', 'c', 'o') /* a unit's icon, type icon */
#define TK_ICON "war3mapImported\\BTNTkGone.blp"

static struct {
    cstring_t expansion;
    char tag;
    cstring_t map;
} const tk_editions[] = {
    { "0", 'R', TE_PATHING },
    { "1", 'X', TE_PATHING_TFT },
};

static uint32_t tk_ed;
static PATHSTR tk_icon, tk_spare; /* the icon dropped from disk to mend the path; a file nothing names */
static char tk_row[ED_CONSOLE_LINE], tk_done[ED_CONSOLE_LINE];
static uint32_t tk_was; /* the broken paths of the fixture map itself (the Knight's icon, a sound ...) */

/* The newest Console row holding text, its index; -1: none. */
static int32_t TK_Row(cstring_t text) {
    for (int32_t i = (int32_t)Ed_ConsoleCount() - 1; i >= 0; i--)
        if (strstr(Ed_ConsoleText((uint32_t)i), text)) return i;
    return -1;
}

static void TK_Step(void) {
    switch (te.stage) {
    case 0: {
        if (!ed.doc.open) break;
        int32_t const r = TK_Row("its model Doodads\\Test\\Flower.mdx does not load; World Editor's InvalidModel stands in.");
        T_ASSERT(r >= 0); /* XNon's, by the name its kind's tab gives it */
        if (r >= 0) snprintf(tk_row, sizeof(tk_row), "%s", Ed_ConsoleText((uint32_t)r));
        Ed_WorkspaceActivatePanel("wc3.console"), te.wait = 1, te.stage++;
        break;
    }
    case 1:
        if (TE_Click(tk_row)) te.wait = 1, te.stage++;
        break;
    case 2:
        T_ASSERT(edoe.open && edoe.tab == W3O_DOODADS && edoe.sel >= 0 && edoe.objs[edoe.sel].id == TK_XNON);
        tk_was = Ed_AssetCheck();
        Ed_ObjTab(W3O_UNITS);
        FOR_LOOP(i, ARRAY_COUNT(edoe.objs)) if (!edoe.objs[i].custom && edoe.objs[i].id == TK_HXFT) Ed_ObjSelect((int32_t)i);
        T_ASSERT(edoe.sel >= 0 && Ed_ObjSet(&edoe.objs[edoe.sel], W3_ObjField(&edoe.data[W3O_UNITS], TK_UICO), 0, TK_ICON, true));
        T_ASSERT(Ed_AssetBroken("icon", TK_ICON));
        T_ASSERT(!Ed_AssetBroken("string", TK_ICON)); /* only a path type is looked for */
        T_ASSERT(!Ed_AssetBroken("model", "_") && !Ed_AssetBroken("modelList", ""));
        te.wait = 1, te.stage++;
        break;
    case 3:
        T_ASSERT(TE_Find(TK_ICON " (not found)")); /* red, and not by colour alone */
        T_EQ(Ed_AssetCheck(), tk_was + 1); /* the fixture's own broken paths, and the icon */
        snprintf(tk_done, sizeof(tk_done), "Check Map Assets: %u paths not found.", tk_was + 1);
        T_ASSERT(TK_Row(tk_done) == (int32_t)Ed_ConsoleCount() - 1);
        T_ASSERT(TK_Row(TK_ICON " is in neither the map nor the game data.") >= 0);
        Ed_DropFiles((cstring_t[]){ tk_icon, tk_spare }, 2);
        te.wait = 1, te.stage++;
        break;
    case 4:
        T_ASSERT(!Ed_AssetBroken("icon", TK_ICON)); /* the import mends it at once */
        T_ASSERT(TE_Find(TK_ICON));
        T_NULL(TE_Find(TK_ICON " (not found)"));
        T_EQ(Ed_AssetCheck(), tk_was);
        T_ASSERT(TK_Row("Nothing in the map's data or script names war3mapImported\\TkSpare.txt.") >= 0);
        T_ASSERT(TK_Row("Nothing in the map's data or script names " TK_ICON) < 0);
        TE_Close(), te.stage++;
        break;
    case 5: {
        char no[ED_MAX_STRING];
        if (TE_Click(TE_Tagged("Nein-#", tk_editions[tk_ed].tag, no, sizeof(no)))) te.stage++;
        break;
    }
    }
}

TEST(editor_assetcheck, broken_paths_are_red_listed_and_mended_by_an_import) {
    snprintf(tk_icon, sizeof(tk_icon), "%s", Test_TempPath("BTNTkGone.blp"));
    snprintf(tk_spare, sizeof(tk_spare), "%s", Test_TempPath("TkSpare.txt"));
    FOR_LOOP(i, 2) {
        FILE *f = fopen(i ? tk_spare : tk_icon, "wb");
        T_NOT_NULL(f);
        if (f) fputs("only the bytes the import holds", f), fclose(f);
    }
    FOR_LOOP(e, sizeof(tk_editions) / sizeof(*tk_editions)) {
        TE_Begin(TK_Step);
        Cvar_Set("fs_expansion", tk_editions[e].expansion);
        tk_ed = e;
        TE_Run(tk_editions[e].map);
        T_EQ(te.stage, 6u);
    }
    Cvar_Set("fs_expansion", "0");
    remove(tk_icon), remove(tk_spare);
}

/* A model value is looked for as the .mdx the engine reads: with .mdl, without an end, and as itself. */
TEST(editor_assetcheck, a_model_value_is_looked_for_as_its_mdx) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    T_ASSERT(ex.Init("Maps\\Launch-generated.w3m"));
    T_EQ(W3_ImportAdd(&ed.doc.map, "TkHero.mdx", false, (uint8_t const *)"model", 5), W3_IMP_OK);
    Ed_AssetCheckForget();
    T_ASSERT(!Ed_AssetBroken("model", "war3mapImported\\TkHero.mdl"));
    T_ASSERT(!Ed_AssetBroken("model", "war3mapImported\\TkHero"));
    T_ASSERT(!Ed_AssetBroken("modelList", "war3mapImported\\TkHero.mdx,war3mapImported/tkhero"));
    T_ASSERT(Ed_AssetBroken("modelList", "war3mapImported\\TkHero.mdl,war3mapImported\\TkHeroes"));
    ex.Shutdown();
}
