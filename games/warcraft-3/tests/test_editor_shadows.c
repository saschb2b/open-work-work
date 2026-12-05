/*
 * test_editor_shadows.c - war3map.shd following the map editor's edits (games/warcraft-3/editor/ed_path.c,
 * docs/editor.md#shadows), with test_editor.h's hand, on Maps\Editor\Pathing.w3m (test_editor_pathing.c describes it).
 * Its 32 by 32 shadow cells hold TS_UNSET, which no bake writes, so a cell holding anything else was baked. The sun is
 * resources-src/EditorData's UI\MiscData.txt: (0.4, 0.2, -0.5) in Reign of Chaos, shadows falling east and a little
 * north, and (-0.2, 0.6, -0.4) in The Frozen Throne's War3x.mpq, falling north and a little west; neither is the stock
 * (0.3, 0.3, -0.25). The one shadow doodad placed is XTst, Doodads\Test\Wall0.mdx (its variation 0 of Doodads.slk's
 * numVar 2; tools/wc3fixturegen.py pathtex), a box 64 wide and 128 high: at 0, -64 it stands on cells 15-16 by 13-14.
 * XFix, placed by a test, casts too, Doodads\Test\Post.mdx at its defScale 1.3. The cliff at vertex (2, 6) is
 * CLdi's, TCliff's models.
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"

#define TS_UNSET 0x01 // the fixture's shadow cells: neither W3_SHADOW_DARK nor lit, so no bake writes it
#define TS_SIDE 32u   // cells; the fixture's war3map.shd is (9 - 1) * 4 on a side

static uint8_t TS_Cell(uint32_t x, uint32_t y) { return ed.doc.shd->bytes[y * TS_SIDE + x]; }

static uint32_t TS_Baked(void) {
    uint32_t n = 0;
    FOR_LOOP(i, TS_SIDE * TS_SIDE) n += ed.doc.shd->bytes[i] != TS_UNSET;
    return n;
}

static uint8_t *TS_Copy(void) {
    uint8_t *copy = malloc(TS_SIDE * TS_SIDE);
    if (copy) memcpy(copy, ed.doc.shd->bytes, TS_SIDE * TS_SIDE);
    return copy;
}

static bool TS_Same(uint8_t const *copy) { return copy && !memcmp(copy, ed.doc.shd->bytes, TS_SIDE * TS_SIDE); }

static bool TS_In(w3CellRect_t r, uint32_t x, uint32_t y) {
    return (int32_t)x >= r.x && (int32_t)x < r.x + r.w && (int32_t)y >= r.y && (int32_t)y < r.y + r.h;
}

/* The cells an edit kept are what a bake of the whole map as the edit leaves it makes there, and every cell outside
 * them is as it was in before. */
static void TS_Agrees(edPathCmd_t const *s, uint8_t const *before) {
    uint8_t full[TS_SIDE * TS_SIDE];
    uint32_t wrong = 0;
    memcpy(full, ed.doc.shd->bytes, sizeof(full));
    T_ASSERT(W3_BuildShadows(&ed.doc.shadows, full, (w3CellRect_t){ 0, 0, TS_SIDE, TS_SIDE }));
    FOR_LOOP(y, TS_SIDE) FOR_LOOP(x, TS_SIDE) {
        bool in = false;
        FOR_LOOP(i, s->count) in |= TS_In(s->at[i], x, y);
        wrong += TS_Cell(x, y) != (in ? full[y * TS_SIDE + x] : before[y * TS_SIDE + x]);
    }
    T_EQ(wrong, 0u);
}

/* The pathing map opens with its shadows as the map holds them; true when they follow the edits. */
static bool TS_Open(editorExport_t const *ex) {
    T_ASSERT(ex->Init(TE_PATHING));
    T_ASSERT(ed.doc.open && ed.doc.shd);
    if (!ed.doc.shd) return false;
    T_EQ(ARRAY_COUNT(ed.doc.shd->bytes), TS_SIDE * TS_SIDE);
    T_EQ(TS_Baked(), 0u); /* opening bakes nothing */
    return true;
}

/* An unedited map saves its war3map.shd as read, and so does an edit taken back. */
TEST(editor, shadows_stay_as_read_until_an_edit) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    if (!TS_Open(&ex)) {
        ex.Shutdown();
        return;
    }
    TE_RemoveSaved("Maps\\Doc\\Unedited.w3m");
    T_ASSERT(Ed_SaveAs("Maps\\Doc\\Unedited.w3m"));
    T_ASSERT(TE_SameAs("Maps\\Doc\\Unedited.w3m", TE_PATHING));
    float const from[2] = { 0, -64 }, to[2] = { -128, -64 };
    Ed_Move(LAYER_DOODADS, 0, from, to);
    T_ASSERT(TS_Baked() > 0);
    Ed_Undo();
    T_EQ(TS_Baked(), 0u);
    TE_RemoveSaved("Maps\\Doc\\Undone.w3m");
    T_ASSERT(Ed_SaveAs("Maps\\Doc\\Undone.w3m"));
    T_ASSERT(TE_SameAs("Maps\\Doc\\Undone.w3m", TE_PATHING));
    ex.Shutdown();
}

/* A stroke bakes the cells its vertices can shade (W3_VertexShadows: the tiles whose cliff models they choose, and
 * along the sun from there), as a bake of the whole map makes them; every other cell stays as the map held it. Undo
 * and redo put the cells back exactly, and the saved map holds them. */
TEST(editor, a_stroke_bakes_the_shadows_around_it) {
    uint8_t unset[TS_SIDE * TS_SIDE];
    memset(unset, TS_UNSET, sizeof(unset));
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    if (!TS_Open(&ex)) {
        ex.Shutdown();
        return;
    }
    edCmd_t const *cmd = TE_Stroke(TE_V(7), TE_V(1)); /* vertex (7, 1), east of the wall */
    T_ASSERT(cmd && cmd->shade.count == 1);
    if (!cmd || cmd->shade.count != 1) {
        ex.Shutdown();
        return;
    }
    edTerrainCmd_t const *t = &cmd->rec.terrain;
    w3CellRect_t const want = W3_VertexShadows(&ed.doc.shadows, t->x, t->y, t->w, t->h), got = cmd->shade.at[0];
    T_ASSERT(got.x == MAX(want.x, 0) && got.y == MAX(want.y, 0) && got.x + got.w == MIN(want.x + want.w, 32));
    T_ASSERT(got.x > 0); /* shadows fall east: the cells west of the vertices' tiles keep theirs */
    T_EQ(TS_Baked(), (uint32_t)(got.w * got.h));
    TS_Agrees(&cmd->shade, unset);
    T_ASSERT(TS_Cell(17, 14) == W3_SHADOW_DARK && TS_Cell(18, 15) == W3_SHADOW_DARK); /* the wall's shadow */
    T_ASSERT(TS_Cell(17, 12) == 0 && TS_Cell(20, 14) == 0);
    uint8_t *after = TS_Copy();
    T_NOT_NULL(after);

    Ed_Undo();
    T_EQ(TS_Baked(), 0u);
    Ed_Redo();
    T_ASSERT(TS_Same(after));
    TE_RemoveSaved("Maps\\Doc\\Shadows.w3m");
    T_ASSERT(Ed_SaveAs("Maps\\Doc\\Shadows.w3m"));
    uint32_t size = 0;
    uint8_t *saved = TE_ReadSaved("Maps\\Doc\\Shadows.w3m", &size);
    w3MapDoc_t doc;
    char err[160] = "";
    T_ASSERT(saved && W3Map_Open(&doc, saved, size, err, sizeof(err)));
    if (saved) {
        W3Map_Decode(&doc);
        w3MapFile_t const *shd = W3Map_Find(&doc, "war3map.shd");
        blobFile_t const *blob = shd ? shd->data : NULL;
        T_ASSERT(blob && ARRAY_COUNT(blob->bytes) == TS_SIDE * TS_SIDE);
        if (blob && after) T_ASSERT(!memcmp(blob->bytes, after, TS_SIDE * TS_SIDE));
        W3Map_Free(&doc);
    }
    free(saved);
    free(after);
    ex.Shutdown();
}

/* A shadow doodad's move bakes the cells its model shades where it stood and where it stands, a delete those where it
 * stood; undo and redo put them back. What casts nothing (a destructable, an id no table lists, a doodad whose shadow
 * is 0, a unit) keeps every cell as it is. */
TEST(editor, a_doodad_edit_bakes_its_shadow) {
    uint8_t unset[TS_SIDE * TS_SIDE];
    memset(unset, TS_UNSET, sizeof(unset));
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    if (!TS_Open(&ex)) {
        ex.Shutdown();
        return;
    }
    float const from[2] = { 0, -64 }, to[2] = { -128, -64 };
    Ed_Move(LAYER_DOODADS, 0, from, to);
    edCmd_t const *cmd = Ed_UndoCmd();
    T_ASSERT(cmd && cmd->shade.count == 2);
    if (!cmd) {
        ex.Shutdown();
        return;
    }
    TS_Agrees(&cmd->shade, unset);
    T_ASSERT(TS_Cell(12, 13) == W3_SHADOW_DARK && TS_Cell(14, 14) == W3_SHADOW_DARK); /* under it and its shadow */
    T_EQ(TS_Cell(18, 15), 0); /* where its shadow fell */
    T_ASSERT(TS_Cell(0, 0) == TS_UNSET && TS_Cell(31, 31) == TS_UNSET);
    uint8_t *moved = TS_Copy();
    T_NOT_NULL(moved);
    Ed_Undo();
    T_EQ(TS_Baked(), 0u);
    Ed_Redo();
    T_ASSERT(TS_Same(moved));

    Ed_Delete(LAYER_DOODADS, 0);
    cmd = Ed_UndoCmd();
    T_ASSERT(cmd && cmd->shade.count == 1);
    if (cmd && moved) TS_Agrees(&cmd->shade, moved);
    T_EQ(TS_Cell(12, 13), 0);
    Ed_Undo();
    T_ASSERT(TS_Same(moved));

    FOR_LOOP(i, 4) { /* XBrg, XBar, Zzzz and XNon */
        Ed_Delete(LAYER_DOODADS, 1);
        cmd = Ed_UndoCmd();
        T_ASSERT(cmd && cmd->kind == CMD_DELETE && !cmd->shade.count && !cmd->shade.cells);
    }
    float const unit[2] = { Ed_Pos(LAYER_UNITS, 0)[0], Ed_Pos(LAYER_UNITS, 0)[1] }, there[2] = { 0, -64 };
    Ed_Move(LAYER_UNITS, 0, unit, there);
    cmd = Ed_UndoCmd();
    T_ASSERT(cmd && cmd->layer == LAYER_UNITS && !cmd->shade.count);
    T_ASSERT(TS_Same(moved));
    free(moved);
    ex.Shutdown();
}

/* A placed shadow doodad bakes the cells its model shades, the model at Doodads.slk's defScale: XFix's post is 56 wide
 * and 72.8 at 1.3, so placed at the centre of cell (16, 8) it stands over the centres of cells 15-17 by 7-9, not over
 * cell (16, 8)'s alone. Undo takes the cells back. */
TEST(editor, a_placed_doodad_bakes_its_shadow) {
    uint8_t unset[TS_SIDE * TS_SIDE];
    memset(unset, TS_UNSET, sizeof(unset));
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    if (!TS_Open(&ex)) {
        ex.Shutdown();
        return;
    }
    dooDoodad_t const post = { .id = MAKEFOURCC('X', 'F', 'i', 'x'), .pos = { 16, -240, 0 }, .scale = { 1, 1, 1 },
                               .flags = 2, .life = 100 };
    T_ASSERT(Ed_Place(LAYER_DOODADS, &post));
    edCmd_t const *cmd = Ed_UndoCmd();
    T_ASSERT(cmd && cmd->kind == CMD_PLACE && cmd->shade.count == 1);
    if (cmd) TS_Agrees(&cmd->shade, unset);
    T_ASSERT(TS_Cell(15, 8) == W3_SHADOW_DARK && TS_Cell(16, 7) == W3_SHADOW_DARK); /* under it, scaled */
    T_EQ(TS_Cell(15, 10), 0); /* north-west of it: its ray passes west of the post */
    T_ASSERT(TS_Cell(14, 8) == TS_UNSET && TS_Cell(16, 6) == TS_UNSET); /* against the sun: not baked */
    Ed_Undo();
    T_EQ(TS_Baked(), 0u);
    ex.Shutdown();
}

/* The sun is the edition's: Reign of Chaos's War3.mpq casts the wall's shadow east, The Frozen Throne's War3x.mpq
 * replaces UI\MiscData.txt and casts it north and a little west, so a stroke's cells reach further west there. */
TEST(editor, shadows_follow_the_edition) {
    static struct {
        cstring_t expansion;
        vec3_t light;
        uint8_t east, north; /* cells (18, 15), east of the wall, and (15, 17), north of it */
    } const editions[] = {
        { "0", { 0.4f, 0.2f, -0.5f }, W3_SHADOW_DARK, 0 },
        { "1", { -0.2f, 0.6f, -0.4f }, 0, W3_SHADOW_DARK },
    };
    int32_t west[2] = { 0, 0 };
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    FOR_LOOP(i, sizeof(editions) / sizeof(*editions)) {
        Cvar_Set("fs_expansion", editions[i].expansion);
        if (!TS_Open(&ex)) {
            ex.Shutdown();
            continue;
        }
        vec3_t const l = ed.doc.shadows.light;
        T_ASSERT(l.x == editions[i].light.x && l.y == editions[i].light.y && l.z == editions[i].light.z);
        edCmd_t const *cmd = TE_Stroke(TE_V(7), TE_V(7)); /* vertex (7, 7): its cells hold the wall's */
        T_ASSERT(cmd && cmd->shade.count == 1);
        if (cmd && cmd->shade.count) west[i] = cmd->shade.at[0].x;
        T_EQ(TS_Cell(18, 15), editions[i].east);
        T_EQ(TS_Cell(15, 17), editions[i].north);
        ex.Shutdown();
    }
    T_ASSERT(west[1] < west[0]);
    Cvar_Set("fs_expansion", "0");
}
