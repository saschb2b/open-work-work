/*
 * test_editor_terrain.c - the map editor's terrain palette and height brushes (games/warcraft-3/editor/ed_terrain.c,
 * docs/editor.md), with test_editor.h's hand. The palette comes from the fixture UI\WorldEditData.txt of each edition
 * (resources-src/EditorData); the brushes paint the codec fixture maps' 5 by 5 vertices (tools/wc3fixturegen.py:
 * vertex i, counted from the south-west corner row by row, is 0x2000 + 4 i high on cliff layer i % 3; the map's corner
 * is at -256, -256, so vertex (2, 2) sits at 0, 0).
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

    ed.brush.shape = 0, ed.brush.size = 0; /* Smooth takes a raised vertex to its 3 by 3 average */
    Ed_BrushTick(BRUSH_RAISE, 0, 0), Ed_BrushTick(BRUSH_RAISE, 0, 0), Ed_BrushTick(BRUSH_RAISE, 0, 0);
    float avg = 0;
    FOR_LOOP(i, 9) avg += Ed_Height(1 + i % 3, 1 + i / 3) / 9.0f;
    T_ASSERT(Ed_BrushTick(BRUSH_SMOOTH, 0, 0));
    T_EQ(Ed_Height(2, 2), (uint16_t)lroundf(avg));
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
