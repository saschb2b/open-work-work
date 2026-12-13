/*
 * test_editor_start.c - the Start panel (games/warcraft-3/editor/ed_start.c, docs/editor/start-page.md) with
 * test_editor.h's hand: with no map open the centre lists the recent maps above New, Open and Open map file; a click
 * on a recent map opens it and the panel is gone; with the map's tab closed it is back. Open map file hands the
 * picker's file, a "download" outside every folder the game reads, to the user's Maps folder and opens the copy; a
 * map file dropped onto the window does the same. The downloads themselves are never written.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#define tst_mkdir(path) _mkdir(path)
#else
#include <sys/stat.h>
#define tst_mkdir(path) mkdir(path, 0755)
#endif

#include "games/warcraft-3/editor/ed_start.h"
#include "games/warcraft-3/editor/ed_tabs.h"
#include "test_editor.h"

#define TST_CODEC "Maps\\Codec\\RoC.w3m" /* the bytes of both downloads */

static char tst_pick[MAX_PATHLEN], tst_drop[MAX_PATHLEN]; /* disk paths of the downloads */

/* The system's picker, as a player choosing the download would answer it. */
static bool TST_Pick(string_t out, uint32_t size) { return snprintf(out, size, "%s", tst_pick) < (int)size; }

/* A download: the Codec map's bytes in a folder of its own outside the editor's home. */
static void TST_Download(string_t out, cstring_t name) {
    void *buf;
    int const len = FS_ReadFileQ3(TST_CODEC, &buf);
    T_ASSERT(len > 0);
    snprintf(out, MAX_PATHLEN, "%s", Test_TempPath("editor-downloads"));
    tst_mkdir(out);
    snprintf(out + strlen(out), MAX_PATHLEN - strlen(out), "/%s", name);
    FILE *f = fopen(out, "wb");
    T_NOT_NULL(f);
    T_EQ(fwrite(buf, 1, (size_t)len, f), (size_t)len);
    fclose(f);
    FS_FreeFile(buf);
}

/* Whether a download still holds the Codec map's bytes. */
static bool TST_Untouched(cstring_t disk) {
    void *buf;
    FILE *f = fopen(disk, "rb");
    int const len = FS_ReadFileQ3(TST_CODEC, &buf);
    uint8_t *got = len > 0 ? malloc((size_t)len + 1) : NULL;
    bool const same = f && got && fread(got, 1, (size_t)len + 1, f) == (size_t)len && !memcmp(got, buf, (size_t)len);
    if (f) fclose(f);
    if (len > 0) FS_FreeFile(buf);
    free(got);
    return same;
}

static void TST_Step(void) {
    switch (te.stage) {
    case 0:
        T_ASSERT(!ed.doc.open);
        T_NOT_NULL(TE_Find(ED_START_RECENT));
        T_NOT_NULL(TE_Find("Neue Karte-R ...")); /* New and Open by World Editor's own menu texts */
        T_NOT_NULL(TE_Find("Karte öffnen-R ..."));
        T_NOT_NULL(TE_Find(ED_START_OPENFILE));
        ed.ei.PickMapFile = TST_Pick;
        if (TE_Click(TE_PATHING)) te.stage++;
        break;
    case 1: if (ed.doc.open) te.wait = 2, te.stage++; break;
    case 2:
        T_STREQ(ed.doc.path, TE_PATHING);
        T_NULL(TE_Find(ED_START_RECENT)); /* a map is open: the centre is the map's */
        Ed_TabsCloseActive();
        te.wait = 2, te.stage++;
        break;
    case 3:
        T_ASSERT(!ed.doc.open);
        T_NOT_NULL(TE_Find(TE_PATHING)); /* still the recent map */
        if (TE_Click(ED_START_OPENFILE)) te.stage++;
        break;
    case 4:
        if (!ed.doc.open) break;
        T_STREQ(ed.doc.path, "Maps\\Download.w3m"); /* the copy in the user's Maps folder */
        T_ASSERT(TE_SameAs("Maps\\Download.w3m", TST_CODEC));
        Ed_TabsCloseActive();
        SDL_PushEvent(&(SDL_Event){ .drop = { .type = SDL_DROPFILE, .file = SDL_strdup(tst_drop) } });
        te.stage++;
        break;
    case 5:
        if (!ed.doc.open) break;
        T_STREQ(ed.doc.path, "Maps\\Dropped.w3m");
        T_ASSERT(TE_SameAs("Maps\\Dropped.w3m", TST_CODEC));
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor, start_panel_lists_recent_maps_and_opens_a_downloaded_map) {
    TE_Begin(TST_Step);
    FOR_LOOP(i, 8) {
        char name[32];
        snprintf(name, sizeof(name), "ed_recent_%u", i);
        Cvar_Set(name, i ? "" : TE_PATHING); /* what the tests before this one opened, and one recent map */
    }
    TST_Download(tst_pick, "Download.w3m");
    TST_Download(tst_drop, "Dropped.w3m");
    FS_AddUserMapsDirectory(); /* as the game does at its start (common/main.c) */
    TE_Run(NULL);
    T_EQ(te.stage, 6u);
    T_ASSERT(TST_Untouched(tst_pick) && TST_Untouched(tst_drop));
    remove(tst_pick), remove(tst_drop);
}
