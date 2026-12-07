/*
 * test_editor_tileset.c - the map editor's Advanced menu (Modify Tileset, Replace Tiles, Replace Cliff Type) and Apply
 * Texture's boundary brushes (games/warcraft-3/editor/ed_tileset.c, ed_terrain.c, docs/editor/tileset.md), with
 * test_editor.h's hand. The fixture data (resources-src/EditorData) lists tilesets N, L and Z in Reign of Chaos and L
 * and N in The Frozen Throne; Terrain.slk has Ldrt, Lgrs, Lrok, Ndrt and Nsnw (snow: unbuildable, unwalkable in Reign
 * of Chaos only), convertTo Ldrt > Ndrt, Lgrs > Nsnw, Nsnw > Lrok, Lrok none; CliffTypes.slk CLdi, CLgr and CNdi (on
 * Ndrt), so every tile but Lrok and Nsnw is a cliff tile. The pathing map (Maps\Editor\Pathing.w3m) is tileset L with
 * Ldrt and Lgrs, CLdi and CLgr, Lgrs on x 1-4 of rows 1 and 2, column 0 boundary, every pathing cell 0x01 (TE_UNSET).
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_doodad.h"

#define TS_TEXTS 4    // edition texts TS_T keeps at once: a step names at most this many

static uint32_t const ts_ldrt = MAKEFOURCC('L', 'd', 'r', 't'), ts_lgrs = MAKEFOURCC('L', 'g', 'r', 's');
static uint32_t const ts_lrok = MAKEFOURCC('L', 'r', 'o', 'k'), ts_ndrt = MAKEFOURCC('N', 'd', 'r', 't');
static uint32_t const ts_nsnw = MAKEFOURCC('N', 's', 'n', 'w'), ts_cndi = MAKEFOURCC('C', 'N', 'd', 'i');

/* The edition a mouse test runs in: its fs_expansion, the letter its strings end in, the pathing of a Nsnw cell. */
static struct {
    cstring_t expansion;
    char tag;
    uint8_t snow;
} const ts_editions[] = {
    { "0", 'R', WC3_PATH_UNSWIMMABLE | WC3_PATH_UNBUILDABLE | WC3_PATH_UNWALKABLE },
    { "1", 'X', WC3_PATH_UNSWIMMABLE | WC3_PATH_UNBUILDABLE },
};

static uint32_t ts_ed;   /* the edition of the running mouse test */
static uint8_t *ts_orig; /* the map's vertices as it opened */

/* A fixture text of the running edition: text with each # the edition's letter. */
static cstring_t TS_T(cstring_t text) {
    static char out[TS_TEXTS][ED_MAX_STRING];
    static uint32_t next;
    char *s = out[next++ % TS_TEXTS], *at = s;
    snprintf(s, ED_MAX_STRING, "%s", text);
    while ((at = strchr(at, '#'))) *at = ts_editions[ts_ed].tag;
    return s;
}

/* The map is open: its vertices as it opened are kept for the steps to compare with. */
static bool TS_Opened(void) {
    if (ed.doc.open && !ts_orig) ts_orig = TE_Copy();
    return ts_orig != NULL;
}

/* The map's ground tiles (or cliff types) are ids, in order. */
static bool TS_List(uint32_t const *list, uint32_t count, uint32_t const *ids, uint32_t n) {
    return count == n && !memcmp(list, ids, n * 4);
}

static bool TS_Grounds(uint32_t const *ids, uint32_t n) {
    return TS_List(ed.doc.w3e->grounds, ARRAY_COUNT(ed.doc.w3e->grounds), ids, n);
}

/* One stroke with a brush at vertex (x, y) as the viewport makes it: press, let go. */
static void TS_Stroke(edBrush_t tool, uint32_t x, uint32_t y) {
    ed.brush.tool = tool;
    T_ASSERT(Ed_BrushBegin(TE_V(x), TE_V(y)));
    ed.drag = DRAG_BRUSH;
    Ed_EndDrag();
}

/* Each edition's [TileSets] in its file's order, named from UI\WorldEditGameStrings.txt (a key it lacks shows as the
 * key); the dialogs' parts from [TilesetDialog], [ReplaceTilesDialog] and [ReplaceCliffTypeDialog] (UseCustom and
 * SwapCheck have a position only); Terrain.slk's convertTo and CliffTypes.slk's ground tiles; Apply Texture's
 * Boundary and Remove Boundary from [MiscBrushes] Nothing and Unnothing. */
TEST(editor, tileset_data_follows_the_edition) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    T_ASSERT(ex.Init(NULL));
    T_EQ(ed.num_tilesets, 3u); /* //#LINENOBETA and the row commented out are passed over */
    T_ASSERT(ed.tilesets[0].id == 'N' && !strcmp(ed.tilesets[0].name, "Nordend-R"));
    T_ASSERT(ed.tilesets[1].id == 'L' && !strcmp(ed.tilesets[1].name, "Lordaeron-Sommer-R"));
    T_ASSERT(ed.tilesets[2].id == 'Z' && !strcmp(ed.tilesets[2].name, "WESTRING_LOCALE_RUINS"));
    T_ASSERT(ed.parts[PART_TS_DLG].w == 531 && ed.parts[PART_TS_DLG].h == 361);
    T_EQ(ed.parts[PART_TS_DLG_NOEXTRA].h, 214);
    T_ASSERT(ed.parts[PART_TS_BASE_BUTTONS].w == 34 && ed.parts[PART_TS_BASE_PAL].y == 67);
    T_ASSERT(ed.parts[PART_TS_USE_CUSTOM].x == 255 && ed.parts[PART_TS_USE_CUSTOM].y == 36);
    T_EQ(ed.parts[PART_TS_USE_CUSTOM].w, 0);
    T_ASSERT(ed.parts[PART_TS_ADD].y == 305 && ed.parts[PART_TS_EXTRA_TITLE].h == 21);
    T_ASSERT(ed.parts[PART_RT_DLG].w == 263 && ed.parts[PART_RT_SWAP].y == 54 && ed.parts[PART_RT_NEW_MENU].y == 29);
    T_ASSERT(ed.parts[PART_RC_DLG].w == 266 && ed.parts[PART_RC_DLG].h == 104 && ed.parts[PART_RC_SWAP].y == 55);
    T_STREQ(Ed_Text(S_MENU_ADVANCED), "Erweitert-R");
    T_STREQ(Ed_Text(S_MODIFYTEXTURES), "Grafikset modifizieren-R");
    T_STREQ(Ed_Text(S_MODTEX_CLIFFNOTE), "HINWEIS-R: Klippen-Felder (rot) bleiben, wie sie sind.");
    T_STREQ(Ed_Text(S_REPLACE_CLIFFTYPE_SWAP), "Beide Klippentypen vertauschen-R");
    T_STREQ(Ed_Text(S_UNDO_REPLACE_TILES), "Felder-Ersatz-R");
    T_ASSERT(ed.tiles[1].convert[0] == ts_nsnw && ed.tiles[1].convert[1] == ts_ndrt && !ed.tiles[1].convert[2]);
    T_EQ(ed.tiles[2].convert[0], 0u); /* Lrok */
    T_ASSERT(ed.cliffs[2].value == ts_cndi && ed.cliffs[2].ground == ts_ndrt);
    T_ASSERT(ed.misc.rows[1].value == BRUSH_BOUNDARY && !strcmp(ed.misc.rows[1].text, "Grenze-R"));
    T_STREQ(ed.misc.rows[1].icon, "ReplaceableTextures\\WorldEditUI\\TestBoundary-R");
    T_ASSERT(ed.misc.rows[2].value == BRUSH_UNBOUNDARY && !strcmp(ed.misc.rows[2].text, "Grenze entfernen-R"));
    ex.Shutdown();

    Cvar_Set("fs_expansion", "1");
    T_ASSERT(ex.Init(NULL));
    T_EQ(ed.num_tilesets, 2u);
    T_ASSERT(ed.tilesets[0].id == 'L' && !strcmp(ed.tilesets[0].name, "Lordaeron-Sommer-X"));
    T_ASSERT(ed.tilesets[1].id == 'N' && !strcmp(ed.tilesets[1].name, "Nordend-X"));
    T_ASSERT(ed.parts[PART_TS_DLG].w == 539 && ed.parts[PART_TS_BASE_BUTTONS].h == 36);
    T_ASSERT(ed.parts[PART_RT_DLG].w == 271 && ed.parts[PART_RC_SWAP].y == 57);
    T_STREQ(Ed_Text(S_MODIFYTEXTURES), "Grafikset modifizieren-X");
    T_ASSERT(ed.misc.count == 2 && ed.misc.rows[1].value == BRUSH_UNBOUNDARY);
    T_STREQ(ed.misc.rows[1].icon, "ReplaceableTextures\\WorldEditUI\\TestUnboundary-X");
    ex.Shutdown();
    Cvar_Set("fs_expansion", "0");
}

/* Boundary sets the vertices' boundary flag and Remove Boundary clears it; nothing else in the vertex changes, and a
 * held brush changes nothing more. A stroke rebuilds the pathing around it: a tile whose south-west corner is boundary
 * is closed to everything (W3_PATH_EDGE), as in every 1.29.2 map (maptool -pathing). Undo puts every byte and cell
 * back. In version 12 the flag is 0x200 of the ground word. */
TEST(editor, boundary_brushes_close_the_tiles_they_mark) {
    FOR_LOOP(e, 2) {
        TE_Begin(NULL);
        Cvar_Set("fs_expansion", ts_editions[e].expansion);
        editorExport_t const ex = GetEditorAPI(&te_import);
        T_ASSERT(ex.Init(TE_PATHING));
        uint8_t *orig = TE_Copy();
        T_NOT_NULL(orig);
        if (!orig) {
            ex.Shutdown();
            break;
        }
        ed.brush.shape = 0, ed.brush.size = 0; /* circle, one vertex */
        T_ASSERT(!Ed_Vertex(3, 2).boundary && Ed_Vertex(0, 4).boundary);
        T_ASSERT(Ed_BrushTick(BRUSH_BOUNDARY, TE_V(3), TE_V(2)));
        war3mapVertex_t const v = Ed_Vertex(3, 2);
        T_ASSERT(v.boundary && v.ground == 1 && !v.blight && v.groundVariation == 0);
        T_EQ(TE_Changed(orig), 1u);
        T_ASSERT(!Ed_BrushTick(BRUSH_BOUNDARY, TE_V(3), TE_V(2)));
        T_ASSERT(Ed_BrushTick(BRUSH_UNBOUNDARY, TE_V(3), TE_V(2)));
        T_EQ(TE_Changed(orig), 0u);

        TS_Stroke(BRUSH_BOUNDARY, 3, 2);
        T_ASSERT(TE_Cell(12, 8) == W3_PATH_EDGE && TE_Cell(15, 11) == W3_PATH_EDGE); /* tile (3, 2) */
        T_ASSERT(TE_Cell(11, 7) != W3_PATH_EDGE && TE_Cell(11, 7) != TE_UNSET); /* tile (2, 1), rebuilt */
        TS_Stroke(BRUSH_UNBOUNDARY, 0, 4);
        T_ASSERT(!Ed_Vertex(0, 4).boundary && Ed_Vertex(0, 3).boundary && Ed_Vertex(0, 5).boundary);
        T_EQ(TE_Cell(0, 16), WC3_PATH_UNSWIMMABLE); /* tile (0, 4): Ldrt, dry, open */
        T_EQ(TE_Cell(0, 12), W3_PATH_EDGE);         /* tile (0, 3): its corner (0, 3) is boundary still */
        T_EQ(ed.doc.count, 2u);
        Ed_Undo(), Ed_Undo();
        T_EQ(TE_Changed(orig), 0u);
        T_ASSERT(TE_Cell(12, 8) == TE_UNSET && TE_Cell(0, 16) == TE_UNSET);
        free(orig);
        ex.Shutdown();
    }
    Cvar_Set("fs_expansion", "0");

    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    T_ASSERT(ex.Init("Maps\\Codec\\F33.w3x")); /* version 12 */
    w3eVertex12_t const was = ed.doc.w3e->verts12[12];
    ed.brush.shape = 0, ed.brush.size = 0;
    T_ASSERT(Ed_BrushTick(BRUSH_BOUNDARY, 0, 0) && Ed_Vertex(2, 2).boundary);
    T_EQ(ed.doc.w3e->verts12[12].ground, (uint16_t)(was.ground | 0x200));
    T_ASSERT(Ed_BrushTick(BRUSH_UNBOUNDARY, 0, 0) && !memcmp(&ed.doc.w3e->verts12[12], &was, sizeof(was)));
    ex.Shutdown();
}

/* By mouse in each edition: Advanced > Modify Tileset; OK on the lists as they are is no edit. Again: the base
 * tileset's menu takes Northrend, whose own tiles (Ndrt, Nsnw) and cliff type (CNdi) become the map's; each vertex
 * takes its tile's convertTo counterpart, each cliff type the one on its ground tile's counterpart (CLgr has none:
 * CNdi, logged). OK is one edit: war3map.w3i takes the letter, the pathing is rebuilt everywhere from the new tiles,
 * Apply Texture and Cliff Type show them, the Doodad palette lists Northrend's objects (of the fixture's, those of
 * every tileset), the renderer gets the new war3map.w3e, and a save holds them. Undo puts the vertices, the lists and
 * the pathing back. */
static void TS_StepBase(void) {
    switch (te.stage) {
    case 0: if (TS_Opened() && TE_Click(TS_T("Erweitert-#"))) te.stage++; break;
    case 1: if (TE_Click(TS_T("Grafikset modifizieren-# ..."))) te.stage++; break;
    case 2:
        if (!TE_Find(TS_T("Basis-Grafikset-#"))) break;
        T_ASSERT(TE_Find(TS_T("Grafikset modifizieren-#")) && TE_Find("14")); /* the title; 16 less 2 tiles */
        T_ASSERT(!TE_Find(TS_T("Zusätzliche Texturen-#")) && TE_Grey(TS_T("Weg-#")));
        if (TE_Click(TS_T("OK-#"))) te.stage++;
        break;
    case 3:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(ed.doc.count == 0 && !Ed_Dirty() && te.updates == 0);
        if (TE_Click(TS_T("Erweitert-#"))) te.stage++;
        break;
    case 4: if (TE_Click(TS_T("Grafikset modifizieren-# ..."))) te.stage++; break;
    case 5: if (TE_Click(TS_T("Lordaeron-Sommer-#"))) te.stage++; break;
    case 6: if (TE_Click(TS_T("Nordend-#"))) te.stage++; break;
    case 7: {
        float x, y;
        if (!TE_Icon("North_Snow", &x, &y) || !TE_Icon("North_Dirt", &x, &y)) break;
        T_ASSERT(ed.doc.w3e->tileset == 'L' && ed.doc.count == 0); /* nothing changes before OK */
        if (TE_Click(TS_T("OK-#"))) te.stage++;
        break;
    }
    case 8: {
        if (ed.dialog != DLG_NONE) break;
        w3eFile_t const *w3e = ed.doc.w3e;
        edCmd_t const *cmd = Ed_UndoCmd();
        T_ASSERT(w3e->tileset == 'N' && !w3e->custom && ed.doc.w3i && ed.doc.w3i->ground == 'N');
        T_ASSERT(TS_Grounds((uint32_t[]){ ts_ndrt, ts_nsnw }, 2));
        T_ASSERT(TS_List(w3e->cliffs, ARRAY_COUNT(w3e->cliffs), &ts_cndi, 1));
        T_ASSERT(Ed_Vertex(2, 1).ground == 1 && Ed_Vertex(6, 2).ground == 0 && Ed_Vertex(2, 6).level == 3);
        T_ASSERT(ed.doc.count == 1 && cmd && cmd->kind == CMD_TILESET);
        T_EQ(TE_Cell(8, 4), ts_editions[ts_ed].snow);  /* nearest (2, 1), Lgrs before, Nsnw now */
        T_EQ(TE_Cell(24, 8), WC3_PATH_UNSWIMMABLE);   /* nearest (6, 2), Ndrt now */
        T_ASSERT(TE_Cell(31, 31) != TE_UNSET);        /* the whole map is rebuilt */
        T_ASSERT(te.updates > 0 && !strcmp(te.update_name, "war3map.w3e") && TE_RendererHasDoc());
        T_STREQ(ed.pal[PAL_TEXTURE].rows[1].text, TS_T("Schnee-#"));
        T_EQ(ed.pal[PAL_CLIFFTYPE].count, 1u);
        T_STREQ(ed.pal[PAL_CLIFFTYPE].rows[0].text, TS_T("Frostklippe-#"));
        T_EQ(ARRAY_COUNT(edd.listed), 3u); /* XRoc of N, XNon and XBrg of every tileset; not XTst, XFix, XBar of L */
        if (ARRAY_COUNT(edd.listed) == 3) T_STREQ(edd.objects[edd.listed[1]].name, TS_T("Blume-#"));
        TE_RemoveSaved("Maps\\Doc\\Tileset.w3m");
        T_ASSERT(Ed_SaveAs("Maps\\Doc\\Tileset.w3m"));
        uint32_t size = 0;
        uint8_t *saved = TE_ReadSaved("Maps\\Doc\\Tileset.w3m", &size);
        w3MapDoc_t doc;
        char err[160] = "";
        T_ASSERT(saved && W3Map_Open(&doc, saved, size, err, sizeof(err)));
        if (saved) {
            W3Map_Decode(&doc);
            w3MapFile_t const *e = W3Map_Find(&doc, "war3map.w3e"), *i = W3Map_Find(&doc, "war3map.w3i");
            T_ASSERT(e && e->data && i && i->data);
            if (e && e->data) T_EQ(((w3eFile_t const *)e->data)->grounds[1], ts_nsnw);
            if (i && i->data) T_EQ(((w3iFile_t const *)i->data)->ground, 'N');
            W3Map_Free(&doc);
        }
        free(saved);
        if (TE_Click(TS_T("Bearbeiten-#"))) te.stage++;
        break;
    }
    case 9: if (TE_Click(TS_T("Rückgängig-#: Grafikset-Änderung-#"))) te.stage++; break;
    case 10:
        if (ed.doc.w3e->tileset != 'L') break;
        T_ASSERT(TS_Grounds((uint32_t[]){ ts_ldrt, ts_lgrs }, 2) && ed.doc.w3i->ground == 'L');
        T_ASSERT(ARRAY_COUNT(ed.doc.w3e->cliffs) == 2 && ed.pal[PAL_CLIFFTYPE].count == 2);
        T_EQ(ARRAY_COUNT(edd.listed), 5u); /* Lordaeron Summer's again */
        T_EQ(TE_Changed(ts_orig), 0u);
        T_ASSERT(TE_Cell(8, 4) == TE_UNSET && TE_Cell(31, 31) == TE_UNSET);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    case 11: if (TE_Click(TS_T("Nein-#"))) te.stage++; break; /* the map differs from the one saved */
    }
}

TEST(editor, modify_tileset_changes_the_base_tileset) {
    FOR_LOOP(e, 2) {
        TE_Begin(TS_StepBase);
        Cvar_Set("fs_expansion", ts_editions[e].expansion);
        ts_ed = e;
        TE_Run(TE_PATHING);
        T_EQ(te.stage, 12u);
        free(ts_orig), ts_orig = NULL;
    }
    Cvar_Set("fs_expansion", "0");
}

/* By mouse: Use custom tileset opens the additional textures. Lrok, of Lordaeron Summer, is added after the map's
 * tiles; Northrend's Nsnw replaces it (Ndrt, a cliff tile, cannot); Shift Left puts Nsnw before Lgrs. OK: the map's
 * lists, the vertices on Lgrs now pointing at its new place. Again, Use custom tileset off asks first: No keeps the
 * custom tiles, Yes takes Lordaeron Summer's own (Ldrt, Lgrs, Lrok), every vertex on the tile it stood on. */
static void TS_StepCustom(void) {
    float x, y;
    switch (te.stage) {
    case 0: if (TS_Opened() && TE_Click("Erweitert-R")) te.stage++; break;
    case 1: if (TE_Click("Grafikset modifizieren-R ...")) te.stage++; break;
    case 2: if (TE_Click("Eigenes Grafikset-R")) te.stage++; break;
    case 3:
        if (!TE_Find("Zusätzliche Texturen-R") || !TE_Icon("Lords_Rock", &x, &y)) break;
        T_ASSERT(TE_Grey("Dazu-R")); /* the chosen additional tile, Ldrt, is the map's */
        TE_Down(x, y), te.release = true, te.stage++;
        break;
    case 4: if (!TE_Grey("Dazu-R") && TE_Click("Dazu-R")) te.stage++; break;
    case 5:
        if (!TE_Find("13")) break;
        T_ASSERT(TE_Grey("Dazu-R")); /* Lrok is the map's now */
        if (TE_Click("Lordaeron-Sommer-R")) te.stage++; /* the additional textures' menu, drawn after the base's */
        break;
    case 6: if (TE_Click("Nordend-R")) te.stage++; break;
    case 7:
        if (!TE_Icon("North_Dirt", &x, &y)) break;
        TE_Down(x, y), te.release = true, te.stage++;
        break;
    case 8:
        if (!TE_Grey("Ersatz-R") || !TE_Icon("North_Snow", &x, &y)) break; /* Ndrt is a cliff tile */
        TE_Down(x, y), te.release = true, te.stage++;
        break;
    case 9: if (!TE_Grey("Ersatz-R") && TE_Click("Ersatz-R")) te.stage++; break;
    case 10:
        if (TE_Icon("Lords_Rock", &x, &y)) break;
        if (TE_Click("Links-R")) te.stage++;
        break;
    case 11: if (TE_Click("OK-R")) te.stage++; break;
    case 12:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(TS_Grounds((uint32_t[]){ ts_ldrt, ts_nsnw, ts_lgrs }, 3) && ed.doc.w3e->custom);
        T_ASSERT(ed.doc.w3e->tileset == 'L' && ARRAY_COUNT(ed.doc.w3e->cliffs) == 2);
        T_ASSERT(Ed_Vertex(2, 1).ground == 2 && Ed_Vertex(4, 2).ground == 2 && Ed_Vertex(5, 1).ground == 0);
        T_EQ(TE_Changed(ts_orig), 8u); /* Lgrs's x 1-4 of rows 1 and 2 */
        T_EQ(TE_Cell(8, 4), WC3_PATH_UNSWIMMABLE | WC3_PATH_UNBUILDABLE); /* Lgrs still */
        T_EQ(ed.pal[PAL_TEXTURE].count, 6u);
        if (TE_Click("Erweitert-R")) te.stage++;
        break;
    case 13: if (TE_Click("Grafikset modifizieren-R ...")) te.stage++; break;
    case 14: if (TE_Find("Zusätzliche Texturen-R") && TE_Click("Eigenes Grafikset-R")) te.stage++; break;
    case 15: if (TE_Find("Zurück zum Standard-Grafikset-R?") && TE_Click("Nein-R")) te.stage++; break;
    case 16: if (TE_Find("Zusätzliche Texturen-R") && TE_Click("Eigenes Grafikset-R")) te.stage++; break;
    case 17: if (TE_Click("Ja-R")) te.stage++; break;
    case 18:
        if (TE_Find("Zusätzliche Texturen-R") || !TE_Icon("Lords_Rock", &x, &y)) break;
        if (TE_Click("OK-R")) te.stage++;
        break;
    case 19:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(TS_Grounds((uint32_t[]){ ts_ldrt, ts_lgrs, ts_lrok }, 3) && !ed.doc.w3e->custom);
        T_EQ(TE_Changed(ts_orig), 0u);
        T_EQ(ed.doc.count, 2u);
        Ed_Undo(), Ed_Undo();
        T_ASSERT(TS_Grounds((uint32_t[]){ ts_ldrt, ts_lgrs }, 2) && !ed.doc.w3e->custom);
        T_ASSERT(TE_Changed(ts_orig) == 0 && TE_Cell(8, 4) == TE_UNSET);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, modify_tileset_edits_a_custom_tileset) {
    TE_Begin(TS_StepCustom);
    ts_ed = 0;
    TE_Run(TE_PATHING);
    T_EQ(te.stage, 20u);
    free(ts_orig), ts_orig = NULL;
}

/* By mouse: Replace Tiles with Swap trades Ldrt's and Lgrs's vertices, one edit that rebuilds their pathing (Reign of
 * Chaos's Lgrs is not buildable); Replace Cliff Type moves every CLdi vertex to CLgr without Swap. The Edit menu names
 * each. */
static void TS_StepReplace(void) {
    switch (te.stage) {
    case 0: if (TS_Opened() && TE_Click("Erweitert-R")) te.stage++; break;
    case 1: if (TE_Click("Felder ersetzen-R ...")) te.stage++; break;
    case 2: if (TE_Find("Alt-R:") && TE_Click("Erde-R")) te.stage++; break; /* the new tile's menu */
    case 3: if (TE_Click("Gras-R")) te.stage++; break;
    case 4: if (TE_Click("Beide Felder vertauschen-R")) te.stage++; break;
    case 5: if (TE_Click("OK-R")) te.stage++; break;
    case 6: {
        if (ed.dialog != DLG_NONE) break;
        edCmd_t const *cmd = Ed_UndoCmd();
        T_ASSERT(cmd && cmd->kind == CMD_REPLACE_TILES && ed.doc.count == 1);
        T_ASSERT(Ed_Vertex(2, 1).ground == 0 && Ed_Vertex(6, 2).ground == 1 && Ed_Vertex(0, 0).ground == 1);
        T_ASSERT(TS_Grounds((uint32_t[]){ ts_ldrt, ts_lgrs }, 2));
        T_EQ(TE_Changed(ts_orig), 81u);
        T_EQ(TE_Cell(8, 4), WC3_PATH_UNSWIMMABLE);
        T_EQ(TE_Cell(24, 8), WC3_PATH_UNSWIMMABLE | WC3_PATH_UNBUILDABLE);
        if (TE_Click("Erweitert-R")) te.stage++;
        break;
    }
    case 7: if (TE_Click("Klippentyp ersetzen-R ...")) te.stage++; break;
    case 8: if (TE_Find("Alter-R:") && TE_Click("Erdklippe-R")) te.stage++; break;
    case 9: if (TE_Click("Grasklippe-R")) te.stage++; break;
    case 10: if (TE_Click("OK-R")) te.stage++; break;
    case 11:
        if (ed.dialog != DLG_NONE) break;
        T_ASSERT(Ed_Vertex(4, 4).cliff == 1 && Ed_Vertex(2, 6).cliff == 1 && Ed_Vertex(2, 6).level == 3);
        T_EQ(ed.doc.count, 2u);
        if (TE_Click("Bearbeiten-R")) te.stage++;
        break;
    case 12: if (TE_Click("Rückgängig-R: Klippentyp-Ersatz-R")) te.stage++; break;
    case 13:
        if (Ed_Vertex(4, 4).cliff != 0) break;
        T_ASSERT(Ed_Vertex(2, 6).ground == 1 && ed.doc.count == 2); /* the swapped tiles stay; redo could bring it */
        Ed_Undo();
        T_ASSERT(TE_Changed(ts_orig) == 0 && TE_Cell(8, 4) == TE_UNSET);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, replaces_tiles_and_cliff_types_by_mouse) {
    TE_Begin(TS_StepReplace);
    ts_ed = 0;
    TE_Run(TE_PATHING);
    T_EQ(te.stage, 14u);
    free(ts_orig), ts_orig = NULL;
}
