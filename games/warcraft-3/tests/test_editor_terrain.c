/*
 * test_editor_terrain.c - the map editor's terrain palette, its height brushes and Apply Texture
 * (games/warcraft-3/editor/ed_terrain.c, docs/editor.md), with test_editor.h's hand. The palette comes from the fixture
 * UI\WorldEditData.txt and TerrainArt\Terrain.slk of each edition (resources-src/EditorData); the height brushes paint
 * the codec fixture maps' 5 by 5 vertices (tools/wc3fixturegen.py: vertex i, counted from the south-west corner row by
 * row, is 0x2000 + 4 i high on cliff layer i % 3; the map's corner is at -256, -256, so vertex (2, 2) sits at 0, 0).
 * The textures paint the pathing fixture's 9 by 9 vertices (Maps\Editor\Pathing.w3m: corner at -512, -512, Ldrt
 * with Lgrs at x 1-4 of rows 1 and 2, blight at (3, 3), cell 0 everywhere, water from x and y 5).
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"

/* The document's vertices as file bytes, for comparing after an edit. */
static uint8_t *TT_Copy(void) {
    size_t const size = (size_t)ed.doc.w3e->width * ed.doc.w3e->height * Ed_VertSize();
    uint8_t *copy = malloc(size);
    if (copy) memcpy(copy, Ed_Verts(), size);
    return copy;
}

static void TT_Restore(uint8_t const *copy) {
    memcpy(Ed_Verts(), copy, (size_t)ed.doc.w3e->width * ed.doc.w3e->height * Ed_VertSize());
}

static uint16_t TT_HeightIn(uint8_t const *verts, uint32_t x, uint32_t y) {
    uint8_t const *v = verts + ((size_t)y * ed.doc.w3e->width + x) * Ed_VertSize();
    return (uint16_t)(v[0] | v[1] << 8);
}

/* Vertices whose bytes differ from copy. */
static uint32_t TT_Changed(uint8_t const *copy) {
    uint32_t n = 0, sz = Ed_VertSize();
    FOR_LOOP(i, ed.doc.w3e->width * ed.doc.w3e->height) n += memcmp(Ed_Verts() + i * sz, copy + i * sz, sz) != 0;
    return n;
}

/* The renderer's last war3map.w3e is the document's terrain as it is now. */
static bool TT_RendererHasDoc(void) {
    uint8_t *out;
    uint32_t size;
    char err[160];
    if (!W3_EncodeFile(W3F_W3E, ed.doc.w3e, &out, &size, err, sizeof(err))) return false;
    bool const same = !strcmp(te.update_name, "war3map.w3e") && size == ARRAY_COUNT(te.update) && !memcmp(out, te.update, size);
    free(out);
    return same;
}

/* A filled square in the colour [WorldEditColors] SelectedButtonOverlay gives, centred on x, y. */
static bool TT_Picked(float x, float y) {
    FOR_LOOP(i, te.num_squares) {
        struct nk_rect const *r = &te.squares[i];
        struct nk_color const c = te.square_colors[i];
        if (c.r == ed.picked.r && c.g == ed.picked.g && c.b == ed.picked.b && c.a == ed.picked.a &&
            fabsf(r->x + r->w / 2 - x) <= TE_SLOP && fabsf(r->y + r->h / 2 - y) <= TE_SLOP)
            return true;
    }
    return false;
}

/* The terrain palette is each edition's UI\WorldEditData.txt: War3.mpq's in Reign of Chaos, War3x.mpq's (replacing it
 * whole) in The Frozen Throne. A row's tooltip is its key's string, a size row's size the number in its key; a size past
 * the widest brush is cut to it, and a key the strings lack shows as the key. */
TEST(editor, terrain_palette_follows_the_edition) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    T_ASSERT(ex.Init(NULL));
    T_EQ(ed.pal[PAL_HEIGHT].count, 5u);
    T_EQ(ed.pal[PAL_SHAPE].count, 2u);
    T_EQ(ed.pal[PAL_SIZE_CIRCLE].count, 4u);
    T_EQ(ed.pal[PAL_SIZE_SQUARE].count, 3u);
    T_STREQ(ed.pal[PAL_HEIGHT].rows[BRUSH_RAISE].text, "Erhöhen-R");
    T_STREQ(ed.pal[PAL_HEIGHT].rows[BRUSH_SMOOTH].text, "Glätten-R");
    T_STREQ(ed.pal[PAL_HEIGHT].rows[BRUSH_PLATEAU].icon, "ReplaceableTextures\\WorldEditUI\\TestPlateau-R");
    T_STREQ(ed.pal[PAL_SHAPE].rows[1].text, "Quadrat-R");
    T_ASSERT(ed.pal[PAL_SIZE_CIRCLE].rows[0].value == 1 && ed.pal[PAL_SIZE_CIRCLE].rows[2].value == 4);
    T_EQ(ed.pal[PAL_SIZE_CIRCLE].rows[3].value, (uint32_t)ED_MAX_BRUSH); /* WESTRING_20, cut */
    T_STREQ(ed.pal[PAL_SIZE_CIRCLE].rows[3].text, "WESTRING_20");
    T_STREQ(ed.pal[PAL_SIZE_SQUARE].rows[2].text, "sechs-R");
    T_EQ(ed.pal[PAL_SIZE_SQUARE].rows[2].value, 6u);
    T_EQ(ed.button, 26);
    T_ASSERT(ed.picked.a == 112 && ed.picked.r == 200 && ed.picked.g == 40 && ed.picked.b == 10); /* A,R,G,B */
    T_STREQ(Ed_Text(S_PALETTE_TERRAIN), "Gelände-Palette-R");
    T_STREQ(Ed_Text(S_UNDO_TERRAIN_BRUSH), "Gelände-Pinsel-R");
    T_STREQ(Ed_Text(S_BRUSH_TEXTURE), "Textur-R"); /* through WESTRING_TEXTURE */
    T_EQ(ed.pal[PAL_TEXTURE].count, 0u);          /* no map: no tiles */
    T_EQ(ARRAY_COUNT(ed.tiles), 2u);
    T_ASSERT(ed.tiles[1].value == MAKEFOURCC('L', 'g', 'r', 's') && !strcmp(ed.tiles[1].text, "Gras-R"));
    T_STREQ(ed.tiles[1].icon, "TerrainArt\\LordaeronSummer\\Lords_Grass");
    T_STREQ(ed.blight.text, "Verseuchung-R");
    T_STREQ(ed.blight.icon, "TerrainArt\\Blight\\Test_Blight-R");
    T_ASSERT(ed.rarity[3] == 1 && ed.rarity[16] == 2 && ed.rarity[17] == 5 && ed.rarity[1] == 0 && ed.rarity_sum == 8);
    T_ASSERT(ed.smooth[0][0] == 0.70f && ed.smooth[0][1] == 0.30f && ed.smooth[1][0] == 1.00f && ed.smooth[1][1] == 0.10f);
    ex.Shutdown();

    Cvar_Set("fs_expansion", "1");
    T_ASSERT(ex.Init(NULL));
    T_EQ(ed.pal[PAL_SIZE_CIRCLE].count, 5u);
    T_EQ(ed.pal[PAL_SIZE_SQUARE].count, 2u);
    T_ASSERT(ed.pal[PAL_SIZE_CIRCLE].rows[4].value == 9 && ed.pal[PAL_SIZE_SQUARE].rows[1].value == 4);
    T_STREQ(ed.pal[PAL_SIZE_CIRCLE].rows[2].text, "fünf-X");
    T_STREQ(ed.pal[PAL_HEIGHT].rows[BRUSH_NOISE].text, "Rauschen-X");
    T_STREQ(ed.pal[PAL_HEIGHT].rows[BRUSH_NOISE].icon, "ReplaceableTextures\\WorldEditUI\\TestNoise-X");
    T_EQ(ed.button, 28);
    T_ASSERT(ed.picked.a == 80 && ed.picked.r == 0 && ed.picked.g == 0 && ed.picked.b == 255);
    T_STREQ(Ed_Text(S_BRUSHSHAPE), "Pinselform-X");
    T_STREQ(Ed_Text(S_BRUSH_TEXTURE), "Textur-X");
    T_ASSERT(ARRAY_COUNT(ed.tiles) == 2 && !strcmp(ed.tiles[0].text, "Erde-X"));
    T_STREQ(ed.tiles[1].icon, "TerrainArt\\LordaeronSummer\\Lords_Grass-X");
    T_STREQ(ed.blight.text, ""); /* War3x.mpq's [MiscBrushes] has no Blight */
    T_ASSERT(ed.rarity[9] == 4 && ed.rarity[17] == 0 && ed.rarity_sum == 4); /* 17 is not in the file */
    T_ASSERT(ed.smooth[0][0] == 0.50f && ed.smooth[0][1] == 0.50f && ed.smooth[1][0] == 0.90f && ed.smooth[1][1] == 0.20f);
    ex.Shutdown();
    Cvar_Set("fs_expansion", "0");
}

/* Each brush once on the document, sizes from the Reign of Chaos fixture: an odd size centres on the nearest vertex, an
 * even one on the nearest cell's middle; a circle leaves the corners of its square out; the fall-off weighs the edge
 * less; vertices off the map are passed over; heights stay within ED_HEIGHT_MIN and ED_HEIGHT_MAX. */
TEST(editor, height_brushes_shape_the_vertices) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    T_ASSERT(ex.Init("Maps\\Codec\\RoC.w3m"));
    T_EQ(Ed_VertSize(), (uint32_t)sizeof(w3eVertex_t));
    uint8_t *orig = TT_Copy();
    T_NOT_NULL(orig);
    if (!orig) {
        ex.Shutdown();
        return;
    }
    uint16_t const centre = Ed_Height(2, 2);
    T_EQ(centre, 0x2000 + 12 * 4);

    ed.brush.shape = 0, ed.brush.size = 0; /* circle, eins-R */
    T_ASSERT(Ed_BrushTick(BRUSH_RAISE, 10, -20)); /* nearest vertex: (2, 2) */
    T_EQ(Ed_Height(2, 2), centre + ED_RAISE_STEP);
    T_EQ(TT_Changed(orig), 1u);
    T_ASSERT(Ed_BrushTick(BRUSH_LOWER, -10, 20));
    T_EQ(TT_Changed(orig), 0u);

    ed.brush.shape = 1, ed.brush.size = 1; /* square, drei-R: (1, 1) to (3, 3); the ring weighs 1 - (1 / 2)^2 */
    T_ASSERT(Ed_BrushTick(BRUSH_RAISE, 0, 0));
    T_EQ(TT_Changed(orig), 9u);
    T_EQ(Ed_Height(2, 2), centre + ED_RAISE_STEP);
    T_EQ(Ed_Height(1, 1), TT_HeightIn(orig, 1, 1) + ED_RAISE_STEP * 3 / 4);
    T_EQ(Ed_Height(3, 2), TT_HeightIn(orig, 3, 2) + ED_RAISE_STEP * 3 / 4);
    T_EQ(Ed_Height(0, 0), TT_HeightIn(orig, 0, 0));
    TT_Restore(orig);

    ed.brush.shape = 0, ed.brush.size = 2; /* circle, vier-R, at a cell's middle: (1, 1) to (4, 4) less the corners */
    T_ASSERT(Ed_BrushTick(BRUSH_RAISE, 64, 64));
    T_EQ(TT_Changed(orig), 12u);
    T_ASSERT(Ed_Height(1, 1) == TT_HeightIn(orig, 1, 1) && Ed_Height(4, 4) == TT_HeightIn(orig, 4, 4));
    T_ASSERT(Ed_Height(1, 2) > TT_HeightIn(orig, 1, 2) && Ed_Height(4, 3) > TT_HeightIn(orig, 4, 3));
    TT_Restore(orig);

    ed.brush.size = 3; /* WESTRING_20, cut to ED_MAX_BRUSH: wider than the map */
    T_ASSERT(Ed_BrushTick(BRUSH_RAISE, 0, 0));
    T_EQ(TT_Changed(orig), 25u);
    TT_Restore(orig);

    ed.brush.shape = 1, ed.brush.size = 1, ed.brush.level = 0x2100;
    T_ASSERT(Ed_BrushTick(BRUSH_PLATEAU, 0, 0));
    FOR_LOOP(i, 9) T_EQ(Ed_Height(1 + i % 3, 1 + i / 3), 0x2100);
    T_EQ(Ed_Height(4, 4), TT_HeightIn(orig, 4, 4));
    TT_Restore(orig);

    /* Smooth, [WorldEditMisc]'s weights over heights from ground zero: vertex (2, 2) raised to 240 takes 0.70 of
     * itself and 0.30 of its eight neighbours' 48, 182.4; Shift's reverse weights 1.00 and 0.10 take the corner (0, 0),
     * at 0, to a tenth of its three neighbours' 16 (4, 20, 24): 1.6. */
    ed.brush.shape = 0, ed.brush.size = 0;
    Ed_BrushTick(BRUSH_RAISE, 0, 0), Ed_BrushTick(BRUSH_RAISE, 0, 0), Ed_BrushTick(BRUSH_RAISE, 0, 0);
    T_EQ(Ed_Height(2, 2), 0x2000 + 240);
    T_ASSERT(Ed_BrushTick(BRUSH_SMOOTH, 0, 0));
    T_EQ(Ed_Height(2, 2), 0x2000 + 182);
    T_EQ(TT_Changed(orig), 1u);
    TT_Restore(orig);
    ed.brush.reverse = true;
    T_ASSERT(Ed_BrushTick(BRUSH_SMOOTH, -256, -256));
    T_EQ(Ed_Height(0, 0), 0x2000 + 2);
    ed.brush.reverse = false;
    TT_Restore(orig);

    ed.brush.shape = 1, ed.brush.size = 1, ed.brush.rng = 12345;
    T_ASSERT(Ed_BrushTick(BRUSH_NOISE, 0, 0));
    T_ASSERT(TT_Changed(orig) > 0);
    FOR_LOOP(i, 25) T_ASSERT(abs(Ed_Height(i % 5, i / 5) - TT_HeightIn(orig, i % 5, i / 5)) <= ED_NOISE_STEP);
    TT_Restore(orig);

    ed.brush.shape = 0, ed.brush.size = 0, ed.brush.level = ED_HEIGHT_MAX;
    T_ASSERT(Ed_BrushTick(BRUSH_PLATEAU, 0, 0));
    T_ASSERT(!Ed_BrushTick(BRUSH_RAISE, 0, 0)); /* at the top already */
    T_EQ(Ed_Height(2, 2), ED_HEIGHT_MAX);
    ed.brush.level = ED_HEIGHT_MIN + ED_RAISE_STEP / 2;
    T_ASSERT(Ed_BrushTick(BRUSH_PLATEAU, 0, 0) && Ed_BrushTick(BRUSH_LOWER, 0, 0));
    T_EQ(Ed_Height(2, 2), ED_HEIGHT_MIN);
    TT_Restore(orig);
    free(orig);
    ex.Shutdown();

    T_ASSERT(ex.Init("Maps\\Codec\\F33.w3x")); /* war3map.w3e version 12: 8-byte vertices */
    T_EQ(Ed_VertSize(), (uint32_t)sizeof(w3eVertex12_t));
    orig = TT_Copy();
    T_NOT_NULL(orig);
    if (!orig) {
        ex.Shutdown();
        return;
    }
    T_ASSERT(Ed_BrushTick(BRUSH_RAISE, 0, 0));
    T_EQ(TT_Changed(orig), 1u);
    T_EQ(Ed_Height(2, 2), TT_HeightIn(orig, 2, 2) + ED_RAISE_STEP);
    uint8_t const *v = Ed_Verts() + 12 * sizeof(w3eVertex12_t), *was = orig + 12 * sizeof(w3eVertex12_t);
    T_ASSERT(!memcmp(v + 2, was + 2, sizeof(w3eVertex12_t) - 2)); /* only the height */
    free(orig);
    ex.Shutdown();
}

/* A stroke: the press applies the brush and the renderer gets the terrain, a held button applies it again each tick
 * through the frame's own path, letting go makes one edit that also lifts the doodads and units the ground under them
 * moved. Undo puts every byte back and the z exactly; a map whose stroke is undone saves as read, a redone one saves
 * the new heights and z. */
TEST(editor, a_terrain_stroke_is_one_edit_with_what_stands_on_it) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    T_ASSERT(ex.Init("Maps\\Codec\\RoC.w3m"));
    uint8_t *orig = TT_Copy();
    T_NOT_NULL(orig);
    if (!orig) {
        ex.Shutdown();
        return;
    }
    uint16_t const centre = Ed_Height(2, 2);
    ed.brush.tool = BRUSH_RAISE, ed.brush.shape = 1, ed.brush.size = 1; /* square, drei-R */
    T_ASSERT(Ed_BrushBegin(0, 0));
    ed.drag = DRAG_BRUSH; /* as the viewport sets it on the press */
    T_EQ(te.updates, 1u);
    T_ASSERT(TT_RendererHasDoc());
    T_EQ(Ed_Height(2, 2), centre + ED_RAISE_STEP);
    Ed_BrushFrame(); /* not a tick yet */
    T_EQ(te.updates, 1u);
    ed.time += ED_BRUSH_TICK;
    Ed_BrushFrame();
    T_EQ(te.updates, 2u);
    T_EQ(Ed_Height(2, 2), centre + 2 * ED_RAISE_STEP);
    T_EQ(ed.doc.count, 0u); /* the edit joins the history when the button goes up */

    Ed_EndDrag();
    T_EQ(ed.drag, DRAG_NONE);
    T_EQ(ed.doc.count, 1u);
    edCmd_t const *cmd = Ed_UndoCmd();
    T_ASSERT(cmd && cmd->kind == CMD_TERRAIN);
    if (!cmd) {
        free(orig), ex.Shutdown();
        return;
    }
    edTerrainCmd_t const *t = &cmd->rec.terrain;
    T_ASSERT(t->x == 1 && t->y == 1 && t->w == 3 && t->h == 3);
    T_EQ(Ed_Pos(LAYER_DOODADS, 0)[2], 16.0f); /* off the map's west edge: its ground did not move */
    float const lifted = Ed_Pos(LAYER_DOODADS, 1)[2], unit = Ed_Pos(LAYER_UNITS, 3)[2];
    T_ASSERT(lifted > 16.0f && Ed_Pos(LAYER_DOODADS, 2)[2] > 16.0f && unit > 0.0f);
    T_EQ(Ed_Pos(LAYER_UNITS, 0)[2], 0.0f);
    T_ASSERT(Ed_Dirty());

    Ed_Undo();
    T_EQ(TT_Changed(orig), 0u);
    T_ASSERT(Ed_Pos(LAYER_DOODADS, 1)[2] == 16.0f && Ed_Pos(LAYER_UNITS, 3)[2] == 0.0f);
    T_EQ(te.updates, 3u);
    T_ASSERT(TT_RendererHasDoc());
    T_ASSERT(!Ed_Dirty());
    TE_RemoveSaved("Maps\\Doc\\Terrain.w3m");
    T_ASSERT(Ed_SaveAs("Maps\\Doc\\Terrain.w3m"));
    T_ASSERT(TE_SameAs("Maps\\Doc\\Terrain.w3m", "Maps\\Codec\\RoC.w3m"));

    Ed_Redo();
    T_EQ(Ed_Height(2, 2), centre + 2 * ED_RAISE_STEP);
    T_ASSERT(Ed_Pos(LAYER_DOODADS, 1)[2] == lifted && Ed_Pos(LAYER_UNITS, 3)[2] == unit);
    T_ASSERT(TT_RendererHasDoc());
    T_ASSERT(Ed_Save());
    uint32_t size = 0;
    uint8_t *saved = TE_ReadSaved("Maps\\Doc\\Terrain.w3m", &size);
    w3MapDoc_t doc;
    char err[160] = "";
    T_ASSERT(saved && W3Map_Open(&doc, saved, size, err, sizeof(err)));
    if (saved) {
        W3Map_Decode(&doc);
        w3MapFile_t const *w3e = W3Map_Find(&doc, "war3map.w3e"), *doo = W3Map_Find(&doc, "war3map.doo");
        T_ASSERT(w3e && w3e->data && doo && doo->data);
        if (w3e && w3e->data) T_EQ(((w3eFile_t const *)w3e->data)->verts[12].height, centre + 2 * ED_RAISE_STEP);
        if (doo && doo->data) T_EQ(((dooFile_t const *)doo->data)->doodads[1].pos[2], lifted);
        W3Map_Free(&doc);
    }
    free(saved);
    free(orig);
    ex.Shutdown();
}

/* By mouse: the Raise button of the palette (its tooltip its string, SelectedButtonOverlay over it once chosen), the
 * vertex under the pointer marked, a held press raising it tick by tick, the Edit menu naming the stroke as World Editor
 * does and taking it back; Escape puts the brush down; the square shape shows its own sizes. */
static uint16_t te_centre;

static void TE_StepStroke(void) {
    struct nk_vec2 p;
    float x, y;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !TE_Icon("TestRaise-R", &x, &y)) break;
        T_ASSERT(TE_Find("Gelände-Palette-R") && TE_Find("Höhe-R") && TE_Find("Pinselform-R") && TE_Find("Pinselgröße-R"));
        te_centre = Ed_Height(2, 2);
        TE_Move(x, y), te.stage++;
        break;
    case 1: if (TE_Find("Erhöhen-R")) TE_Down(te.mx, te.my), te.release = true, te.stage++; break;
    case 2:
        if (ed.brush.tool != BRUSH_RAISE || !Ed_Project(0, 0, 0, &p)) break;
        T_ASSERT(TT_Picked(te.mx, te.my));
        TE_Move(p.x, p.y), te.stage++;
        break;
    case 3:
        T_EQ(te.circles, 1u); /* eins-R: one vertex */
        TE_Down(te.mx, te.my), te.stage++;
        break;
    case 4:
        T_EQ(ed.drag, DRAG_BRUSH);
        if (Ed_Height(2, 2) < te_centre + 2 * ED_RAISE_STEP) break; /* held: again a tick later */
        T_EQ(ed.doc.count, 0u);
        TE_Up(), te.stage++;
        break;
    case 5:
        T_EQ(ed.doc.count, 1u);
        T_ASSERT(TE_Drawn("Maps\\Codec\\RoC.w3m *"));
        if (TE_Click("Bearbeiten-R")) te.stage++;
        break;
    case 6: if (TE_Click("Rückgängig-R: Gelände-Pinsel-R")) te.stage++; break;
    case 7:
        if (Ed_Height(2, 2) != te_centre) break;
        T_ASSERT(!Ed_Dirty());
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 8:
        T_EQ(ed.brush.tool, -1);
        T_EQ(te.circles, 0u);
        if (TE_Icon("TestSquare-R", &x, &y)) TE_Down(x, y), te.release = true, te.stage++;
        break;
    case 9:
        if (!TE_Icon("TestSquare3-R", &x, &y)) break;
        T_EQ(TE_Icon("TestCircle4-R", &p.x, &p.y), 0); /* the circle's sizes are gone */
        TE_Down(x, y), te.release = true, te.stage++;
        break;
    case 10:
        if (ed.brush.size != 1) break;
        T_EQ(ed.brush.shape, 1u);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, paints_terrain_by_mouse_from_the_palette) {
    TE_Begin(TE_StepStroke);
    TE_Run("Maps\\Codec\\RoC.w3m");
    T_EQ(te.stage, 11u);
}

/* ------------------------------------------------------------------------------------------------ Apply Texture */

#define TT_PATHING "Maps\\Editor\\Pathing.w3m"
#define TT_V(x) (-512.0f + 128.0f * (x)) /* the pathing map's vertex x (or y) in world units */

/* What painting may change in a version 11 vertex: the ground nibble, the blight flag, the ground variation. */
static bool TT_OnlyPaint(uint8_t const *orig) {
    FOR_LOOP(i, ed.doc.w3e->width * ed.doc.w3e->height) {
        uint8_t const *a = Ed_Verts() + i * sizeof(w3eVertex_t), *b = orig + i * sizeof(w3eVertex_t);
        if (memcmp(a, b, 4) || a[6] != b[6] || (a[4] & ~0x2F) != (b[4] & ~0x2F) || (a[5] & ~0x1F) != (b[5] & ~0x1F))
            return false;
    }
    return true;
}

static uint8_t TT_Cell(uint32_t x, uint32_t y) { return ed.doc.wpm->cells[y * ed.doc.wpm->width + x]; }

/* Apply Texture's buttons are the open map's tiles in war3map.w3e's order, named and drawn as TerrainArt\Terrain.slk
 * gives them, then [MiscBrushes] Blight; a texture brush chosen for one map goes down when another opens. */
TEST(editor, apply_texture_shows_the_maps_tiles) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    T_ASSERT(ex.Init(TT_PATHING));
    edPalette_t const *pal = &ed.pal[PAL_TEXTURE];
    T_EQ(pal->count, 3u);
    T_ASSERT(!strcmp(pal->rows[0].text, "Erde-R") && !strcmp(pal->rows[1].text, "Gras-R"));
    T_STREQ(pal->rows[0].icon, "TerrainArt\\LordaeronSummer\\Lords_Dirt");
    T_STREQ(pal->rows[2].text, "Verseuchung-R");
    T_ASSERT(pal->rows[1].atlas.width == TE_ATLAS_W && pal->rows[1].atlas.height == TE_ATLAS_H && pal->rows[1].gl);
    T_ASSERT(pal->rows[2].atlas.width == TE_ATLAS_H && pal->rows[2].gl);
    ed.brush.tool = BRUSH_TILE;
    T_ASSERT(Ed_Open(TT_PATHING));
    T_EQ(ed.brush.tool, -1);
    ex.Shutdown();

    Cvar_Set("fs_expansion", "1");
    T_ASSERT(ex.Init(TT_PATHING));
    T_EQ(pal->count, 2u); /* no Blight row in War3x.mpq */
    T_STREQ(pal->rows[1].icon, "TerrainArt\\LordaeronSummer\\Lords_Grass-X");
    ex.Shutdown();
    Cvar_Set("fs_expansion", "0");
}

/* A tile becomes the ground of the vertices under the brush and takes their blight away; a vertex that was another
 * tile draws its cell from [TerrainCellRarity] (Reign of Chaos fixture: 03, 16 and 17, 1 : 2 : 5), one that was the
 * same keeps its cell, so a held brush changes nothing more. Blight sets the flag and leaves the tile. Heights, water,
 * the other flags, cliffs and the cliff variation stay. In version 12 the same fields sit elsewhere. */
TEST(editor, texture_brushes_paint_tiles_and_blight) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    T_ASSERT(ex.Init(TT_PATHING));
    T_EQ(Ed_VertSize(), (uint32_t)sizeof(w3eVertex_t));
    uint8_t *orig = TT_Copy();
    T_NOT_NULL(orig);
    if (!orig) {
        ex.Shutdown();
        return;
    }
    T_ASSERT(Ed_Tile(2, 2) == 1 && Ed_Tile(3, 3) == 0 && Ed_Blighted(3, 3));
    ed.brush.shape = 1, ed.brush.size = 1, ed.brush.ground = 1, ed.brush.rng = 7; /* square, drei-R: (2, 2) to (4, 4) */
    T_ASSERT(Ed_BrushTick(BRUSH_TILE, TT_V(3), TT_V(3)));
    FOR_LOOP(i, 9) {
        uint32_t const x = 2 + i % 3, y = 2 + i / 3, cell = Ed_Variation(x, y);
        T_EQ(Ed_Tile(x, y), 1u);
        T_ASSERT(y == 2 ? cell == 0 : cell == 3 || cell == 16 || cell == 17);
    }
    T_ASSERT(!Ed_Blighted(3, 3));
    T_EQ(TT_Changed(orig), 6u); /* the row already grass is as it was */
    T_ASSERT(TT_OnlyPaint(orig));
    T_ASSERT(!Ed_BrushTick(BRUSH_TILE, TT_V(3), TT_V(3)));

    ed.brush.shape = 0, ed.brush.size = 0; /* circle, eins-R */
    T_ASSERT(Ed_BrushTick(BRUSH_BLIGHT, TT_V(6), TT_V(2)));
    T_ASSERT(Ed_Blighted(6, 2) && Ed_Tile(6, 2) == 0 && Ed_Variation(6, 2) == 0);
    T_ASSERT(!Ed_BrushTick(BRUSH_BLIGHT, TT_V(6), TT_V(2)));
    ed.brush.ground = 0;
    T_ASSERT(Ed_BrushTick(BRUSH_TILE, TT_V(6), TT_V(2))); /* the same tile: only the blight goes */
    T_ASSERT(!Ed_Blighted(6, 2) && Ed_Variation(6, 2) == 0);
    T_ASSERT(TT_OnlyPaint(orig));
    TT_Restore(orig);

    /* The whole map painted over and over: the cells come in [TerrainCellRarity]'s proportions, 1 : 2 : 5, and no
     * other cell ever. */
    uint32_t counts[ED_CELL_IDS] = { 0 }, n = 0;
    ed.brush.size = 3, ed.brush.rng = 1; /* WESTRING_20, cut to ED_MAX_BRUSH: the whole map */
    FOR_LOOP(round, 51) { /* round 0 makes the map one tile; from then on every vertex changes tile every round */
        ed.brush.ground = round % 2;
        Ed_BrushTick(BRUSH_TILE, 0, 0);
        FOR_LOOP(i, round ? 81 : 0) counts[Ed_Variation(i % 9, i / 9)]++, n++;
    }
    T_EQ(counts[3] + counts[16] + counts[17], n);
    T_ASSERT(counts[3] > n / 8 * 8 / 10 && counts[3] < n / 8 * 12 / 10);
    T_ASSERT(counts[16] > n / 4 * 8 / 10 && counts[16] < n / 4 * 12 / 10);
    T_ASSERT(counts[17] > n * 5 / 8 * 9 / 10 && counts[17] < n * 5 / 8 * 11 / 10);
    TT_Restore(orig);
    free(orig);
    ex.Shutdown();

    Cvar_Set("fs_expansion", "1"); /* The Frozen Throne fixture: every painted vertex draws cell 09 */
    T_ASSERT(ex.Init(TT_PATHING));
    ed.brush.shape = 0, ed.brush.size = 0, ed.brush.ground = 1;
    T_ASSERT(Ed_BrushTick(BRUSH_TILE, TT_V(6), TT_V(2)));
    T_ASSERT(Ed_Tile(6, 2) == 1 && Ed_Variation(6, 2) == 9);
    ex.Shutdown();
    Cvar_Set("fs_expansion", "0");

    T_ASSERT(ex.Init("Maps\\Codec\\F33.w3x")); /* version 12: vertex 12 is Ldrt, ramp, cliff variation 4, cell 1 */
    T_EQ(Ed_VertSize(), (uint32_t)sizeof(w3eVertex12_t));
    w3eVertex12_t const was = ed.doc.w3e->verts12[12];
    T_ASSERT(Ed_Tile(2, 2) == 0 && Ed_Variation(2, 2) == 1);
    ed.brush.shape = 0, ed.brush.size = 0, ed.brush.ground = 1;
    T_ASSERT(Ed_BrushTick(BRUSH_TILE, 0, 0) && Ed_BrushTick(BRUSH_BLIGHT, 0, 0));
    w3eVertex12_t const *v = &ed.doc.w3e->verts12[12];
    T_ASSERT(Ed_Tile(2, 2) == 1 && Ed_Blighted(2, 2) && v->ground == (was.ground | 0x80 | 1));
    T_ASSERT((v->detail & 7) == (was.detail & 7) && (Ed_Variation(2, 2) == 3 || Ed_Variation(2, 2) >= 16));
    T_ASSERT(v->height == was.height && v->water == was.water && v->cliff == was.cliff);
    ex.Shutdown();
}

/* A texture stroke paints at the press and wherever the pointer passes, and is one edit when the button goes up. It
 * rebuilds the pathing cells around what it painted from the edition's Terrain.slk (Reign of Chaos grass is not
 * buildable, The Frozen Throne's is) or with blight; the blight mask the renderer draws follows. Undo puts every byte
 * and cell back; a save keeps the painted tiles. */
TEST(editor, a_texture_stroke_is_one_edit_with_its_pathing) {
    static struct { cstring_t expansion; uint8_t grass; } const editions[] = {
        { "0", WC3_PATH_UNSWIMMABLE | WC3_PATH_UNBUILDABLE },
        { "1", WC3_PATH_UNSWIMMABLE },
    };
    FOR_LOOP(e, 2) {
        TE_Begin(NULL);
        Cvar_Set("fs_expansion", editions[e].expansion);
        editorExport_t const ex = GetEditorAPI(&te_import);
        T_ASSERT(ex.Init(TT_PATHING));
        uint8_t *orig = TT_Copy();
        T_NOT_NULL(orig);
        if (!orig) {
            ex.Shutdown();
            break;
        }
        uint32_t const gen = ed.doc.blight.generation;
        T_ASSERT(ed.doc.blight.cells && ed.doc.blight.cells[3 * 9 + 3] && ed.doc.blight.cell_size == TILE_SIZE);
        ed.brush.tool = BRUSH_TILE, ed.brush.ground = 1, ed.brush.shape = 0, ed.brush.size = 0;
        T_ASSERT(Ed_BrushBegin(TT_V(6), TT_V(2)));
        ed.drag = DRAG_BRUSH; /* as the viewport sets it on the press */
        T_EQ(te.updates, 1u);
        Ed_BrushMove(TT_V(7), TT_V(2)); /* painted at once, no tick needed */
        T_EQ(te.updates, 2u);
        T_ASSERT(Ed_Tile(6, 2) == 1 && Ed_Tile(7, 2) == 1);
        T_EQ(TT_Cell(24, 8), 0x01); /* the pathing waits for the button */
        Ed_EndDrag();
        T_EQ(ed.doc.count, 1u);
        edCmd_t const *cmd = Ed_UndoCmd();
        T_ASSERT(cmd && cmd->kind == CMD_TERRAIN && cmd->rec.terrain.x == 6 && cmd->rec.terrain.w == 2);
        T_ASSERT(cmd && !ARRAY_COUNT(cmd->rec.terrain.lifts)); /* no ground moved */
        T_ASSERT(TT_Cell(24, 8) == editions[e].grass && TT_Cell(28, 8) == editions[e].grass);
        T_EQ(TT_Cell(16, 8), 0x01); /* nearest (4, 2): not rebuilt */

        ed.brush.tool = BRUSH_BLIGHT;
        T_ASSERT(Ed_BrushBegin(TT_V(7), TT_V(3)));
        ed.drag = DRAG_BRUSH;
        Ed_EndDrag();
        T_EQ(ed.doc.count, 2u);
        T_EQ(TT_Cell(28, 12), WC3_PATH_UNSWIMMABLE | WC3_PATH_BLIGHTED);
        T_ASSERT(ed.doc.blight.cells[3 * 9 + 7] && ed.doc.blight.generation > gen);
        T_ASSERT(TT_RendererHasDoc());

        Ed_Undo(), Ed_Undo();
        T_EQ(TT_Changed(orig), 0u);
        T_ASSERT(TT_Cell(24, 8) == 0x01 && TT_Cell(28, 12) == 0x01 && !ed.doc.blight.cells[3 * 9 + 7]);
        T_ASSERT(TT_RendererHasDoc());
        Ed_Redo();
        TE_RemoveSaved("Maps\\Doc\\Texture.w3m");
        T_ASSERT(Ed_SaveAs("Maps\\Doc\\Texture.w3m"));
        uint32_t size = 0;
        uint8_t *saved = TE_ReadSaved("Maps\\Doc\\Texture.w3m", &size);
        w3MapDoc_t doc;
        char err[160] = "";
        T_ASSERT(saved && W3Map_Open(&doc, saved, size, err, sizeof(err)));
        if (saved) {
            W3Map_Decode(&doc);
            w3MapFile_t const *w3e = W3Map_Find(&doc, "war3map.w3e"), *wpm = W3Map_Find(&doc, "war3map.wpm");
            T_ASSERT(w3e && w3e->data && wpm && wpm->data);
            if (w3e && w3e->data) T_EQ(((w3eFile_t const *)w3e->data)->verts[2 * 9 + 7].ground & 0x0F, 1);
            if (wpm && wpm->data) T_EQ(((wpmFile_t const *)wpm->data)->cells[8 * 32 + 28], editions[e].grass);
            W3Map_Free(&doc);
        }
        free(saved);
        free(orig);
        ex.Shutdown();
    }
    Cvar_Set("fs_expansion", "0");
}

/* By mouse: Apply Texture's grass button shows its texture's upper-left cell; chosen, a press and a drag paint the
 * vertices under the pointer; Blight's button paints blight, which the view hands the renderer; the Edit menu takes it
 * back; Escape puts the brush down; quitting asks about the grass still painted. */
static void TE_StepTexture(void) {
    struct nk_vec2 p;
    float x, y;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !TE_Icon("Lords_Grass", &x, &y) || !TE_Icon("Test_Blight-R", &p.x, &p.y)) break;
        T_ASSERT(TE_Find("Textur-R") != NULL);
        FOR_LOOP(i, te.num_images) {
            if (te.images[i].rect.x + te.images[i].rect.w / 2 != x || te.images[i].rect.y + te.images[i].rect.h / 2 != y)
                continue;
            T_ASSERT(!te.images[i].region[0] && !te.images[i].region[1]);
            T_ASSERT(te.images[i].region[2] == TE_ATLAS_H / 4 && te.images[i].region[3] == TE_ATLAS_H / 4);
        }
        T_EQ(te.blighted, 1u); /* (3, 3) */
        TE_Move(x, y), te.stage++;
        break;
    case 1: if (TE_Find("Gras-R")) TE_Down(te.mx, te.my), te.release = true, te.stage++; break;
    case 2:
        if (ed.brush.tool != BRUSH_TILE || !Ed_Project(TT_V(6), TT_V(2), 0, &p)) break;
        T_EQ(ed.brush.ground, 1u);
        T_ASSERT(TT_Picked(te.mx, te.my));
        TE_Move(p.x, p.y), te.stage++;
        break;
    case 3: TE_Down(te.mx, te.my), te.stage++; break;
    case 4:
        if (ed.drag != DRAG_BRUSH || Ed_Tile(6, 2) != 1 || !Ed_Project(TT_V(7), TT_V(2), 0, &p)) break;
        TE_Move(p.x, p.y), te.stage++;
        break;
    case 5: if (Ed_Tile(7, 2) == 1) TE_Up(), te.stage++; break;
    case 6:
        T_EQ(ed.doc.count, 1u);
        if (TE_Icon("Test_Blight-R", &x, &y)) TE_Down(x, y), te.release = true, te.stage++;
        break;
    case 7:
        if (ed.brush.tool != BRUSH_BLIGHT || !Ed_Project(TT_V(2), TT_V(4), 0, &p)) break;
        TE_Down(p.x, p.y), te.stage++;
        break;
    case 8: if (Ed_Blighted(2, 4)) TE_Up(), te.stage++; break;
    case 9:
        if (te.blighted != 2) break;
        T_EQ(ed.doc.count, 2u);
        T_ASSERT(te.mask.width == 9 && te.mask.cell_size == TILE_SIZE && te.mask.origin.x == -512.0f);
        if (TE_Click("Bearbeiten-R")) te.stage++;
        break;
    case 10: if (TE_Click("Rückgängig-R: Gelände-Pinsel-R")) te.stage++; break;
    case 11:
        if (te.blighted != 1) break;
        T_ASSERT(!Ed_Blighted(2, 4) && Ed_Tile(7, 2) == 1);
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 12:
        T_EQ(ed.brush.tool, -1);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    case 13: if (TE_Click("Nein-R")) te.stage++; break; /* the grass is still painted: quit without saving */
    }
}

TEST(editor, paints_textures_by_mouse_from_the_palette) {
    TE_Begin(TE_StepTexture);
    TE_Run(TT_PATHING);
    T_EQ(te.stage, 14u);
}
