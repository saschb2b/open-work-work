/*
 * test_editor_log.c - the editor's start-up log (games/warcraft-3/editor/ed_unit.c's Ed_ProfileGaps, docs/editor/units-and-items.md)
 * with test_editor.h's hand, in each edition: the objects whose profile lacks a Name or an Art are named on one line
 * for each table, not on a line each. The fixture's critter nXcp has no Art.
 */
#include <string.h>
#include <unistd.h>

#include "test_editor.h"

#define TL_LOG 65536 // bytes of the editor's start-up log the test reads: the fixtures write about 3 KB

/* The editor started and shut down with stderr in a file; what it wrote, NUL-terminated, in out. */
static void TL_Start(cstring_t expansion, char *out) {
    cstring_t const path = Test_TempPath("editor-start.log");
    editorExport_t const ex = GetEditorAPI(&te_import);
    FILE *file;
    size_t len = 0;
    fflush(stderr);
    int const saved = dup(fileno(stderr));
    T_ASSERT(saved >= 0 && freopen(path, "w", stderr));
    Cvar_Set("fs_expansion", expansion);
    bool const ok = ex.Init(NULL);
    ex.Shutdown();
    fflush(stderr);
    T_ASSERT(dup2(saved, fileno(stderr)) >= 0);
    close(saved);
    T_ASSERT(ok);
    if ((file = fopen(path, "r"))) len = fread(out, 1, TL_LOG - 1, file), fclose(file);
    out[len] = '\0';
}

/* How many lines of the log hold the text. */
static uint32_t TL_Lines(cstring_t log, cstring_t text) {
    uint32_t n = 0;
    for (cstring_t p = strstr(log, text); p; p = strstr(p + 1, text)) n++;
    return n;
}

TEST(editor, objects_without_art_are_logged_on_one_line_a_table) {
    static char log[TL_LOG];
    static cstring_t const editions[] = { "0", "1" };
    FOR_LOOP(e, sizeof(editions) / sizeof(*editions)) {
        TE_Begin(NULL);
        TL_Start(editions[e], log);
        cstring_t const line = strstr(log, "units and items no Art: ");
        T_ASSERT(line && strstr(line, "nXcp") && strstr(line, "nXcp") < strchr(line, '\n'));
        T_EQ(TL_Lines(log, "units and items no Art: "), 1u);
        T_ASSERT(TL_Lines(log, " no Art") <= 3); /* units and items, abilities, upgrades */
        T_EQ(TL_Lines(log, "give nXcp no Art"), 0u);
    }
    Cvar_Set("fs_expansion", "0");
}
