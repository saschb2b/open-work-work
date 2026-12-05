/*
 * test_editor_cliff.c - the map editor's Apply Cliff and Cliff Type (games/warcraft-3/editor/ed_terrain.c,
 * docs/editor.md), with test_editor.h's hand. The buttons come from the fixture UI\WorldEditData.txt and
 * TerrainArt\CliffTypes.slk of each edition (resources-src/EditorData). The brushes work on the pathing fixture's 9
 * by 9 vertices (Maps\Editor\Pathing.w3m): corner at -512, -512, all on layer 2 with cliff type 0 (of CLdi and CLgr)
 * but (2, 6) on layer 3, Lgrs at x 1-4 of rows 1 and 2, water from x and y 5, the dry vertices' water level 0x1E00;
 * doodad 4, XNon, at -320, 128 between vertices (1, 5) and (2, 5). Reign of Chaos's LSha lies 0.5 layers under its
 * water level, The Frozen Throne's 0.75, so one layer of water is 64 deep (deep water) in the one and 32 (shallow) in
 * the other.
 */
#include <stdlib.h>
#include <string.h>

#include "games/warcraft-3/common/war3map_vertices.h"
#include "test_editor.h"

/* The largest span of cliff layers over the four corners of any cell of the map. */
static uint32_t TC_Span(void) {
    uint32_t span = 0;
    FOR_LOOP(y, ed.doc.w3e->height - 1) FOR_LOOP(x, ed.doc.w3e->width - 1) {
        uint32_t lo = ED_MAX_LAYER, hi = 0;
        FOR_LOOP(k, 4) lo = MIN(lo, Ed_Vertex(x + (k & 1), y + (k >> 1)).level),
                       hi = MAX(hi, Ed_Vertex(x + (k & 1), y + (k >> 1)).level);
        span = MAX(span, hi - lo);
    }
    return span;
}

/* One stroke with a brush at vertex (x, y) as the viewport makes it: press, let go. */
static void TC_Stroke(edBrush_t tool, uint32_t x, uint32_t y) {
    ed.brush.tool = tool;
    T_ASSERT(Ed_BrushBegin(TE_V(x), TE_V(y)));
    ed.drag = DRAG_BRUSH;
    Ed_EndDrag();
}

/* Apply Cliff is [CliffBrushes]' rows, the layer brushes from Decrease Two to Increase Two, then [MiscBrushes]
 * DeepWater, ShallowWater and Ramp; War3x.mpq's file has a sixth layer row (cut) and no ShallowWater. Cliff Type is the
 * open map's cliff types as each edition's CliffTypes.slk names them, each drawn with the ground tile it lays. */
TEST(editor, apply_cliff_follows_the_edition) {
    static edBrush_t const roc[] = { BRUSH_DEC_TWO, BRUSH_DEC_ONE, BRUSH_SAME_LEVEL, BRUSH_INC_ONE, BRUSH_INC_TWO,
                                     BRUSH_DEEP_WATER, BRUSH_SHALLOW_WATER, BRUSH_RAMP };
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    edPalette_t const *pal = &ed.pal[PAL_CLIFF], *types = &ed.pal[PAL_CLIFFTYPE];
    T_ASSERT(ex.Init(TE_PATHING));
    T_EQ(pal->count, 8u);
    FOR_LOOP(i, 8) T_EQ(pal->rows[i].value, (uint32_t)roc[i]);
    T_STREQ(pal->rows[0].text, "Zwei runter-R");
    T_STREQ(pal->rows[3].icon, "ReplaceableTextures\\WorldEditUI\\TestIncOne-R");
    T_ASSERT(!strcmp(pal->rows[5].text, "Tiefes Wasser-R") && !strcmp(pal->rows[6].text, "Flaches Wasser-R"));
    T_STREQ(pal->rows[7].text, "Rampe-R");
    T_STREQ(Ed_Text(S_BRUSH_CLIFF), "Klippe-R");
    T_STREQ(Ed_Text(S_BRUSH_CLIFFTYPE), "Klippentyp-R");
    T_EQ(ARRAY_COUNT(ed.cliffs), 3u); /* the map lists two of them */
    T_EQ(types->count, 2u);
    T_ASSERT(!strcmp(types->rows[0].text, "Erdklippe-R") && !strcmp(types->rows[1].text, "Grasklippe-R"));
    T_STREQ(types->rows[0].icon, "TerrainArt\\LordaeronSummer\\Lords_Dirt");
    T_EQ(types->rows[1].value, (uint32_t)MAKEFOURCC('C', 'L', 'g', 'r'));
    T_ASSERT(types->rows[1].gl && types->rows[1].atlas.width == TE_ATLAS_W);
    ed.brush.cliff = 1;
    T_ASSERT(Ed_Open(TE_PATHING));
    T_EQ(ed.brush.cliff, 0u); /* another map: its first cliff type */
    ex.Shutdown();

    Cvar_Set("fs_expansion", "1");
    T_ASSERT(ex.Init(TE_PATHING));
    T_EQ(pal->count, 7u);
    T_ASSERT(pal->rows[4].value == BRUSH_INC_TWO && pal->rows[5].value == BRUSH_DEEP_WATER);
    T_ASSERT(pal->rows[6].value == BRUSH_RAMP && !strcmp(pal->rows[6].text, "Rampe-X"));
    T_STREQ(pal->rows[4].icon, "ReplaceableTextures\\WorldEditUI\\TestIncTwo-X");
    T_STREQ(Ed_Text(S_BRUSH_CLIFF), "Klippe-X");
    T_STREQ(types->rows[0].text, "Erdklippe-X");
    T_STREQ(types->rows[0].icon, "TerrainArt\\LordaeronSummer\\Lords_Grass-X"); /* War3x.mpq's CLdi lays Lgrs */
    ex.Shutdown();
    Cvar_Set("fs_expansion", "0");
}

/* A layer brush gives its vertices the layer the stroke began on moved by its step, within 0 and 15, and the Cliff Type
 * chosen; holding it there changes nothing more. Around it the layers move only as far as keeps every cell within two
 * layers: a second Increase Two from the top lifts the ring around it to 4 and leaves the ring past that on 2. */
TEST(editor, cliff_brushes_set_layers_and_settle) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    T_ASSERT(ex.Init(TE_PATHING));
    uint8_t *orig = TE_Copy();
    T_NOT_NULL(orig);
    if (!orig) {
        ex.Shutdown();
        return;
    }
    ed.brush.shape = 0, ed.brush.size = 0, ed.brush.layer = 2; /* circle, eins-R: one vertex */
    T_ASSERT(Ed_BrushTick(BRUSH_INC_TWO, TE_V(4), TE_V(3)));
    T_EQ(Ed_Vertex(4, 3).level, 4u);
    T_EQ(TE_Changed(orig), 1u); /* two layers up: the ring around keeps its layer */
    T_ASSERT(!Ed_BrushTick(BRUSH_INC_TWO, TE_V(4), TE_V(3)));
    ed.brush.layer = 4, ed.brush.cliff = 1; /* a second stroke, begun on the top, with CLgr */
    T_ASSERT(Ed_BrushTick(BRUSH_INC_TWO, TE_V(4), TE_V(3)));
    T_ASSERT(Ed_Vertex(4, 3).level == 6 && Ed_Vertex(4, 3).cliff == 1);
    FOR_LOOP(i, 9) {
        war3mapVertex_t const v = Ed_Vertex(3 + i % 3, 2 + i / 3);
        T_ASSERT(i == 4 || (v.level == 4 && v.cliff == 0)); /* settled: the layer moves, the cliff type stays */
    }
    T_ASSERT(Ed_Vertex(2, 1).level == 2 && Ed_Vertex(6, 5).level == 2 && Ed_Vertex(2, 6).level == 3);
    T_EQ(TE_Changed(orig), 9u);
    T_EQ(TC_Span(), 2u);

    TE_Restore(orig);
    ed.brush.layer = 14, ed.brush.cliff = 0;
    T_ASSERT(Ed_BrushTick(BRUSH_INC_TWO, TE_V(4), TE_V(4)));
    T_EQ(Ed_Vertex(4, 4).level, (uint32_t)ED_MAX_LAYER); /* 16, cut to the 4 layer bits */
    T_ASSERT(Ed_Vertex(5, 4).level == 13 && Ed_Vertex(2, 6).level == 11 && Ed_Vertex(0, 8).level == 7);
    T_EQ(TC_Span(), 2u);
    TE_Restore(orig);
    ed.brush.layer = 1;
    T_ASSERT(Ed_BrushTick(BRUSH_DEC_TWO, TE_V(4), TE_V(4)));
    T_ASSERT(Ed_Vertex(4, 4).level == 0 && Ed_Vertex(5, 4).level == 2); /* -1, cut to 0 */
    free(orig);
    ex.Shutdown();
}

/* Shallow Water and Deep Water lower the ground one and two layers under the layer the stroke began on and flood it
 * under a surface at that layer's ground, water level 0x2000 for layer 2; the dry vertices around take the same level.
 * The pathing follows each edition's LSha: one layer down is deep water in Reign of Chaos and shallow water, walkable,
 * in The Frozen Throne; two layers down is deep in both. Undo puts every byte back. */
TEST(editor, water_brushes_flood_below_the_layer_pressed) {
    static struct {
        cstring_t expansion;
        uint32_t shape, size; /* a 3 by 3 brush: square drei-R, circle drei-X */
        uint8_t one;          /* a cell all of whose corners are one layer under the water */
    } const editions[] = {
        { "0", 1, 1, WC3_PATH_UNBUILDABLE | WC3_PATH_UNWALKABLE },
        { "1", 0, 1, WC3_PATH_UNBUILDABLE },
    };
    FOR_LOOP(e, 2) {
        TE_Begin(NULL);
        Cvar_Set("fs_expansion", editions[e].expansion);
        editorExport_t const ex = GetEditorAPI(&te_import);
        T_ASSERT(ex.Init(TE_PATHING));
        uint8_t *orig = TE_Copy();
        T_NOT_NULL(orig);
        if (!orig) {
            ex.Shutdown();
            break;
        }
        ed.brush.shape = editions[e].shape, ed.brush.size = editions[e].size;
        TC_Stroke(BRUSH_SHALLOW_WATER, 2, 3); /* x 1-3 of rows 2-4 */
        war3mapVertex_t const wet = Ed_Vertex(2, 3), shore = Ed_Vertex(4, 3);
        T_ASSERT(wet.level == 1 && wet.water && wet.waterlevel == 0x2000 && Ed_Vertex(1, 2).water);
        T_ASSERT(shore.level == 2 && !shore.water && shore.waterlevel == 0x2000);
        T_EQ(Ed_Vertex(5, 3).waterlevel, 0x1E00u); /* past the ring around the brush */
        T_EQ(TE_Cell(8, 12), editions[e].one);    /* tile (2, 3), nearest (2, 3) */
        ed.brush.shape = 0, ed.brush.size = 0;
        TC_Stroke(BRUSH_DEEP_WATER, 6, 2);
        T_ASSERT(Ed_Vertex(6, 2).level == 0 && Ed_Vertex(6, 2).water && Ed_Vertex(7, 2).level == 2);
        T_EQ(TE_Cell(24, 8), WC3_PATH_UNBUILDABLE | WC3_PATH_UNWALKABLE); /* a cliff under deep water is deep water */
        T_EQ(TC_Span(), 2u);
        T_EQ(ed.doc.count, 2u);
        T_ASSERT(TE_RendererHasDoc());
        Ed_Undo(), Ed_Undo();
        T_EQ(TE_Changed(orig), 0u);
        T_ASSERT(TE_Cell(8, 12) == 0x01 && TE_Cell(24, 8) == 0x01);
        free(orig);
        ex.Shutdown();
    }
    Cvar_Set("fs_expansion", "0");
}

/* Ramp joins the two layers of a straight cliff where the brush lies across its foot: the foot, the vertex above it and
 * the one below become a ramp, as wide as the brush, and the renderer lifts the foot half a layer. The cliff's wall is
 * walkable then. Where there is no cliff, Ramp changes nothing; a layer brush over a ramp takes it away. */
TEST(editor, ramp_brush_joins_the_layers_of_a_cliff) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    T_ASSERT(ex.Init(TE_PATHING));
    ed.brush.shape = 1, ed.brush.size = 1; /* square, drei-R */
    T_ASSERT(!Ed_BrushTick(BRUSH_RAMP, TE_V(6), TE_V(2)));
    TC_Stroke(BRUSH_INC_ONE, 2, 7); /* x 1-3 of rows 6-8 up to layer 3: a cliff north of row 5 */
    T_ASSERT(Ed_Vertex(2, 7).level == 3 && Ed_Vertex(1, 6).level == 3 && Ed_Vertex(2, 5).level == 2);
    T_ASSERT(TE_Cell(6, 22) & WC3_PATH_UNWALKABLE); /* tile (1, 5), across the cliff */
    TC_Stroke(BRUSH_RAMP, 2, 5);
    FOR_LOOP(i, 9) T_ASSERT(Ed_Vertex(1 + i % 3, 4 + i / 3).ramp);
    T_ASSERT(!Ed_Vertex(2, 7).ramp && !Ed_Vertex(2, 3).ramp && !Ed_Vertex(4, 5).ramp && !Ed_Vertex(0, 5).ramp);
    war3mapVertex_t const foot = Ed_Vertex(2, 5), l = Ed_Vertex(1, 5), r = Ed_Vertex(3, 5);
    war3mapVertex_t const below = Ed_Vertex(2, 4), above = Ed_Vertex(2, 6);
    war3mapVertex_t const *const side[4] = { &l, &r, &below, &above };
    T_ASSERT(W3E_RampMidpoint(&foot, side));
    T_EQ(TE_Cell(6, 22), WC3_PATH_UNSWIMMABLE);
    T_EQ(ed.doc.count, 2u);
    ed.brush.shape = 0, ed.brush.size = 0, ed.brush.layer = 2;
    T_ASSERT(Ed_BrushTick(BRUSH_SAME_LEVEL, TE_V(2), TE_V(5)));
    T_ASSERT(!Ed_Vertex(2, 5).ramp && Ed_Vertex(2, 5).level == 2 && Ed_Vertex(2, 4).ramp);
    ex.Shutdown();
}

/* A cliff stroke is one edit: what stands on the vertices it raised goes up a layer with them, undo puts every byte and
 * the doodad back, and a save keeps the new layers. */
TEST(editor, a_cliff_stroke_is_one_edit_with_what_stands_on_it) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    T_ASSERT(ex.Init(TE_PATHING));
    uint8_t *orig = TE_Copy();
    T_NOT_NULL(orig);
    if (!orig) {
        ex.Shutdown();
        return;
    }
    float const z = Ed_Pos(LAYER_DOODADS, 4)[2]; /* XNon */
    ed.brush.shape = 1, ed.brush.size = 1;
    TC_Stroke(BRUSH_INC_ONE, 1, 5); /* x 0-2 of rows 4-6 */
    T_EQ(ed.doc.count, 1u);
    edCmd_t const *cmd = Ed_UndoCmd();
    T_ASSERT(cmd && cmd->kind == CMD_TERRAIN && cmd->rec.terrain.x == 0 && cmd->rec.terrain.w == 3);
    T_EQ(Ed_Pos(LAYER_DOODADS, 4)[2], z + TILE_SIZE);
    Ed_Undo();
    T_EQ(TE_Changed(orig), 0u);
    T_EQ(Ed_Pos(LAYER_DOODADS, 4)[2], z);
    Ed_Redo();
    TE_RemoveSaved("Maps\\Doc\\Cliff.w3m");
    T_ASSERT(Ed_SaveAs("Maps\\Doc\\Cliff.w3m"));
    uint32_t size = 0;
    uint8_t *saved = TE_ReadSaved("Maps\\Doc\\Cliff.w3m", &size);
    w3MapDoc_t doc;
    char err[160] = "";
    T_ASSERT(saved && W3Map_Open(&doc, saved, size, err, sizeof(err)));
    if (saved) {
        W3Map_Decode(&doc);
        w3MapFile_t const *w3e = W3Map_Find(&doc, "war3map.w3e");
        T_ASSERT(w3e && w3e->data);
        if (w3e && w3e->data) T_EQ(((w3eFile_t const *)w3e->data)->verts[5 * 9 + 1].cliff & 0x0F, 3);
        W3Map_Free(&doc);
    }
    free(saved);
    free(orig);
    ex.Shutdown();
}

/* By mouse: Increase One from Apply Cliff, CLgr from Cliff Type (the second button drawn with the grass texture,
 * below Apply Texture's), a press and a drag raise the vertices under the pointer with that cliff type as one edit;
 * Escape puts the brush down; quitting asks about the cliff still there. */
static void TC_StepCliff(void) {
    struct nk_vec2 p;
    float x, y;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !TE_Icon("TestIncOne-R", &x, &y)) break;
        T_ASSERT(TE_Find("Klippe-R") && TE_Find("Klippentyp-R"));
        TE_Move(x, y), te.stage++;
        break;
    case 1: if (TE_Find("Eins hoch-R")) TE_Down(te.mx, te.my), te.release = true, te.stage++; break;
    case 2:
        if (ed.brush.tool != BRUSH_INC_ONE || !TE_IconN("Lords_Grass", 1, &x, &y)) break;
        TE_Down(x, y), te.release = true, te.stage++;
        break;
    case 3:
        if (ed.brush.cliff != 1 || !Ed_Project(TE_V(3), TE_V(3), 0, &p)) break;
        T_EQ(ed.brush.tool, BRUSH_INC_ONE); /* choosing a cliff type keeps the brush */
        TE_Move(p.x, p.y), te.stage++;
        break;
    case 4: TE_Down(te.mx, te.my), te.stage++; break;
    case 5:
        if (ed.drag != DRAG_BRUSH || Ed_Vertex(3, 3).level != 3 || !Ed_Project(TE_V(4), TE_V(3), 0, &p)) break;
        TE_Move(p.x, p.y), te.stage++;
        break;
    case 6: if (Ed_Vertex(4, 3).level == 3) TE_Up(), te.stage++; break;
    case 7:
        T_EQ(ed.doc.count, 1u);
        T_ASSERT(Ed_Vertex(3, 3).cliff == 1 && Ed_Vertex(4, 3).cliff == 1 && Ed_Vertex(5, 3).level == 2);
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 8:
        T_EQ(ed.brush.tool, -1);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    case 9: if (TE_Click("Nein-R")) te.stage++; break;
    }
}

TEST(editor, raises_cliffs_by_mouse_from_the_palette) {
    TE_Begin(TC_StepCliff);
    TE_Run(TE_PATHING);
    T_EQ(te.stage, 10u);
}
