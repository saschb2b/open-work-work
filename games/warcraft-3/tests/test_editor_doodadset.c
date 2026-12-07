/*
 * test_editor_doodadset.c - what the Doodad palette opens on (games/warcraft-3/editor/ed_doodadset.c,
 * docs/editor/doodad-palette.md), with test_editor.h's hand on the pathing maps (tileset L). The fixture's
 * UI\WorldEditData.txt differs per edition and from retail: [WorldEditMisc] DefaultDoodadCategory is K in Reign of
 * Chaos (the second category) and T in The Frozen Throne (the third), [TileSets] holds N, L, Z and L, N, and
 * Doodads.slk's XRoc (Asche, category Q) is of the tilesets A and N only.
 */
#include <string.h>
#include <unistd.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_doodad.h"
#include "games/warcraft-3/editor/ed_doodadset.h"

#define TS_LOG 4096 // bytes of the log the default's refusals write: three lines of about 100

/* An edition's fixture: its map, its strings' suffix letter, the default category's letter and two of its objects'
 * names, one in the default category and one outside it, and what Northrend lists. */
typedef struct {
    cstring_t expansion, map;
    char letter, cat;
    cstring_t in, out, north;
} tsEdition_t;

static tsEdition_t const ts_editions[] = {
    { "0", TE_PATHING, 'R', 'K', "Blume-R", "Mauer-R", "Asche-R|Blume-R|Brücke-R (lang-R)" },
    { "1", TE_PATHING_TFT, 'X', 'T', "Fass-X", "Blume-X", "Asche-X|Blume-X|Brücke-X (lang-X)|Frost-X" },
};

static tsEdition_t const *ts_e; /* the edition a step runs in */

/* A fixture string with the edition's letter for each '?'. */
static cstring_t TS_S(cstring_t text) {
    static char buf[4][ED_MAX_STRING];
    static uint32_t n;
    char *s = buf[n++ & 3];
    snprintf(s, sizeof(buf[0]), "%s", text);
    for (char *q = s; (q = strchr(q, '?')) != NULL;) *q = ts_e->letter;
    return s;
}

/* The palette's objects by name, '|' between them. */
static cstring_t TS_Listed(void) {
    static char out[512];
    out[0] = '\0';
    FOR_EACH_ARRAY(uint32_t, i, edd.listed)
        snprintf(out + strlen(out), sizeof(out) - strlen(out), "%s%s", out[0] ? "|" : "", edd.objects[*i].name);
    return out;
}

/* By mouse: the Layer menu brings the Doodad palette on the data's default category with the map's tileset named
 * over it; the drop-down's Northrend lists that tileset's objects and leaves the category; one of them, which the
 * map's own tileset does not offer, is placed in the map, whose tileset stays. */
static void TS_Step(void) {
    edList_t const *list = ed.doc.open ? Ed_List(LAYER_DOODADS) : NULL;
    switch (te.stage) {
    case 0: if (list && TE_Click(TS_S("Ebene-?"))) te.stage++; break;
    case 1: if (TE_Click(TS_S("Doodads-?"))) te.stage++; break;
    case 2:
        if (!TE_Find(TS_S("Doodad-Palette-?")) || !TE_Find(ts_e->in)) break;
        T_ASSERT(edd.cat < edd.num_cats && edd.cats[edd.cat].b.value == (uint8_t)ts_e->cat);
        T_ASSERT(!TE_Find(ts_e->out));
        T_EQ(edd.tileset, (uint8_t)'L');
        T_ASSERT(!TE_Find(TS_S("Nordend-?")));
        if (TE_Click(TS_S("Lordaeron-Sommer-?"))) te.stage++;
        break;
    case 3: if (TE_Click(TS_S("Nordend-?"))) te.stage++; break;
    case 4:
        if (edd.tileset != 'N' || !TE_Find(TS_S("Nordend-?"))) break;
        T_STREQ(TS_Listed(), ts_e->north);
        T_ASSERT(edd.cats[edd.cat].b.value == (uint8_t)ts_e->cat && edd.object == -1);
        T_ASSERT(!TE_Find(TS_S("Lordaeron-Sommer-?")) && !TE_Find(TS_S("Fass-?")) && !TE_Find(TS_S("Mauer-?")));
        T_EQ(ed.doc.count, 0u);
        T_ASSERT(Ed_DoodadChoose(FS_SLKKey("XRoc")));
        te.stage++;
        break;
    case 5: {
        if (!TE_Find(TS_S("Asche-?"))) break;
        T_EQ(edd.cats[edd.cat].b.value, (uint8_t)'Q');
        T_ASSERT(Ed_PlaceAt(0, 0));
        dooDoodad_t const *recs = (dooDoodad_t const *)list->recs;
        T_EQ(ARRAY_COUNT(list->recs), 6u);
        T_EQ(recs[5].id, FS_SLKKey("XRoc"));
        T_ASSERT(ed.doc.w3e->tileset == 'L' && edd.tileset == 'N');
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
    case 6: if (TE_Click(TS_S("Nein-?"))) te.stage++; break;
    }
}

TEST(editor, doodad_palette_opens_on_the_default_category_and_lists_another_tileset) {
    FOR_LOOP(e, sizeof(ts_editions) / sizeof(*ts_editions)) {
        ts_e = &ts_editions[e];
        TE_Begin(TS_Step);
        Cvar_Set("fs_expansion", ts_e->expansion);
        TE_Run(ts_e->map);
        T_EQ(te.stage, 7u);
        /* the map opened again: its own tileset's objects */
        editorExport_t const ex = GetEditorAPI(&te_import);
        T_ASSERT(ex.Init(ts_e->map));
        T_EQ(edd.tileset, (uint8_t)'L');
        T_ASSERT(strstr(TS_Listed(), "Mauer-") && !strstr(TS_Listed(), "Asche-"));
        ex.Shutdown();
    }
    Cvar_Set("fs_expansion", "0");
}

/* A file without the key, a letter no category has and a value that is no letter leave the first category and are
 * logged; a category's letter is taken. */
TEST(editor, doodad_default_category_missing_or_unknown_is_logged) {
    static char log[TS_LOG];
    static struct {
        cstring_t text, logged;
        char cat;
    } const cases[] = {
        { "[WorldEditMisc]\nDefaultTileset=L\n", "DefaultDoodadCategory (missing) names no category", 'Q' },
        { "[WorldEditMisc]\nDefaultDoodadCategory=D\n", "DefaultDoodadCategory D names no category", 'Q' },
        { "[WorldEditMisc]\nDefaultDoodadCategory=TK\n", "DefaultDoodadCategory TK names no category", 'Q' },
        { "[WorldEditMisc]\nDefaultDoodadCategory=T\n", NULL, 'T' },
    };
    cstring_t const path = Test_TempPath("editor-doodadset.log");
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    Cvar_Set("fs_expansion", "0");
    T_ASSERT(ex.Init(TE_PATHING));
    FOR_LOOP(c, sizeof(cases) / sizeof(*cases)) {
        stbIniCache_t ini = { 0 };
        char text[128];
        FILE *file;
        size_t len = 0;
        snprintf(text, sizeof(text), "%s", cases[c].text);
        T_ASSERT(Stb_IniCacheLoadBuffer(&ini, text));
        edd.cat = 0;
        fflush(stderr);
        int const saved = dup(fileno(stderr));
        T_ASSERT(saved >= 0 && freopen(path, "w", stderr));
        Ed_DoodadDefault(&ini);
        fflush(stderr);
        T_ASSERT(dup2(saved, fileno(stderr)) >= 0);
        close(saved);
        if ((file = fopen(path, "r"))) len = fread(log, 1, TS_LOG - 1, file), fclose(file);
        log[len] = '\0';
        T_EQ(edd.cats[edd.cat].b.value, (uint8_t)cases[c].cat);
        T_ASSERT(cases[c].logged ? strstr(log, cases[c].logged) != NULL : !log[0]);
        Stb_IniCacheFree(&ini);
    }
    ex.Shutdown();
}
