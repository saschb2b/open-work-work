/*
 * test_editor_pathing.c - war3map.wpm following the map editor's edits (games/warcraft-3/editor/ed_path.c,
 * docs/editor.md#pathing), with test_editor.h's hand. Maps\Editor\Pathing.w3m (tools/wc3fixturegen.py pathing) has 9 by
 * 9 vertices, its corner at -512, -512, all at ground zero: Lgrs on x 1-4 of rows 1 and 2, (3, 3) blighted, (2, 6) a
 * layer up and x and y 5-8 under water, 60 deep by Reign of Chaos's LSha and 28 by The Frozen Throne's
 * (resources-src/EditorData). Its 32 by 32 cells hold TP_UNSET, which no rule builds, so a cell holding anything else
 * was rebuilt. Its doodads, in order: XTst, a 4 by 4 wall at 0, -64 (cells 14-17 by 12-15); XBrg, a bridge at 256, 256
 * (cells 22-25 both ways); XBar, a destructable that is no bridge; Zzzz, in no table; XNon, whose pathTex is "_".
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"

#define TP_MAP "Maps\\Editor\\Pathing.w3m"
#define TP_UNSET 0x01 // WC3_PATH_* value of every fixture cell: bit 0 is no flag, so no rule builds it
#define TP_SIDE 32u   // cells; the fixture's war3map.wpm is (9 - 1) * 4 on a side

static uint8_t TP_At(uint32_t x, uint32_t y) { return ed.doc.wpm->cells[y * ed.doc.wpm->width + x]; }

/* Rebuilt cells, those not TP_UNSET, in x0..x1 by y0..y1. */
static uint32_t TP_Rebuilt(uint32_t x0, uint32_t y0, uint32_t x1, uint32_t y1) {
    uint32_t n = 0;
    for (uint32_t y = y0; y <= y1; y++) for (uint32_t x = x0; x <= x1; x++) n += TP_At(x, y) != TP_UNSET;
    return n;
}

static uint32_t TP_All(void) { return TP_Rebuilt(0, 0, TP_SIDE - 1, TP_SIDE - 1); }

static uint8_t *TP_Copy(void) {
    uint8_t *copy = malloc(TP_SIDE * TP_SIDE);
    if (copy) memcpy(copy, ed.doc.wpm->cells, TP_SIDE * TP_SIDE);
    return copy;
}

static bool TP_Same(uint8_t const *copy) { return copy && !memcmp(copy, ed.doc.wpm->cells, TP_SIDE * TP_SIDE); }

/* One Raise tick with the smallest round brush at x, y, as one stroke. */
static edCmd_t const *TP_Stroke(float x, float y) {
    ed.brush.tool = BRUSH_RAISE, ed.brush.shape = 0, ed.brush.size = 0;
    T_EQ(ed.pal[PAL_SIZE_CIRCLE].rows[0].value, 1u);
    T_ASSERT(Ed_BrushBegin(x, y));
    ed.drag = DRAG_BRUSH; /* as the viewport sets it on the press */
    Ed_EndDrag();
    edCmd_t const *cmd = Ed_UndoCmd();
    T_ASSERT(cmd && cmd->kind == CMD_TERRAIN);
    return cmd;
}

/* The pathing map opens as it is; true when its pathing follows the edits. */
static bool TP_Open(editorExport_t const *ex) {
    T_ASSERT(ex->Init(TP_MAP));
    T_ASSERT(ed.doc.open && ed.doc.repath && ed.doc.wpm);
    if (!ed.doc.repath || !ed.doc.wpm) return false;
    T_ASSERT(ed.doc.wpm->width == TP_SIDE && ed.doc.wpm->height == TP_SIDE);
    T_EQ(TP_All(), 0u); /* opening rebuilds nothing */
    return true;
}

/* A stroke rebuilds the cells its vertices decide (W3_VertexCells: the tiles they are corners of and the cells nearest
 * them) from the terrain as it leaves it and the doodads over them; every other cell stays as the map held it. Undo
 * and redo put the cells back exactly, and the saved map holds them. */
TEST(editor, a_stroke_rebuilds_the_pathing_around_it) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    if (!TP_Open(&ex)) {
        ex.Shutdown();
        return;
    }
    edCmd_t const *cmd = TP_Stroke(128, 128); /* vertex (5, 5), lifted 16 out of water 60 deep */
    T_ASSERT(cmd && cmd->path.count == 1);
    if (cmd) T_ASSERT(cmd->path.at[0].x == 16 && cmd->path.at[0].y == 16 && cmd->path.at[0].w == 8);
    T_EQ(TP_Rebuilt(16, 16, 23, 23), 64u);
    T_EQ(TP_All(), 64u);
    T_EQ(TP_At(16, 16), WC3_PATH_UNSWIMMABLE); /* dry ground nearest (4, 4) */
    T_EQ(TP_At(18, 18), WC3_PATH_UNSWIMMABLE | WC3_PATH_UNBUILDABLE); /* nearest (5, 5), on a tile partly dry: shore */
    T_EQ(TP_At(20, 20), WC3_PATH_UNBUILDABLE); /* nearest (5, 5), 44 deep, on a tile all under water: shallow */
    T_EQ(TP_At(22, 20), WC3_PATH_UNBUILDABLE | WC3_PATH_UNWALKABLE); /* nearest (6, 5), 60 deep: deep water */
    T_EQ(TP_At(22, 22), 0); /* under the bridge, which clears every cell its texture marks */
    uint8_t *after = TP_Copy();
    T_NOT_NULL(after);

    Ed_Undo();
    T_EQ(TP_All(), 0u);
    Ed_Redo();
    T_ASSERT(TP_Same(after));
    TE_RemoveSaved("Maps\\Doc\\Pathing.w3m");
    T_ASSERT(Ed_SaveAs("Maps\\Doc\\Pathing.w3m"));
    uint32_t size = 0;
    uint8_t *saved = TE_ReadSaved("Maps\\Doc\\Pathing.w3m", &size);
    w3MapDoc_t doc;
    char err[160] = "";
    T_ASSERT(saved && W3Map_Open(&doc, saved, size, err, sizeof(err)));
    if (saved) {
        W3Map_Decode(&doc);
        w3MapFile_t const *wpm = W3Map_Find(&doc, "war3map.wpm");
        T_ASSERT(wpm && wpm->data);
        if (wpm && wpm->data && after) T_ASSERT(!memcmp(((wpmFile_t const *)wpm->data)->cells, after, TP_SIDE * TP_SIDE));
        W3Map_Free(&doc);
    }
    free(saved);
    free(after);
    ex.Shutdown();
}

/* A doodad's move rebuilds the cells under its pathing texture where it stood and where it stands, a delete those where
 * it stood; undo and redo put them back. What stamps nothing (a destructable that is no bridge, an id no table lists, a
 * "_" pathTex, a unit) leaves every cell as it is. */
TEST(editor, a_doodad_edit_rebuilds_its_footprint) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    if (!TP_Open(&ex)) {
        ex.Shutdown();
        return;
    }
    float const from[2] = { 0, -64 }, to[2] = { -64, -64 };
    T_ASSERT(Ed_Pos(LAYER_DOODADS, 0)[0] == from[0] && Ed_Pos(LAYER_DOODADS, 0)[1] == from[1]);
    Ed_Move(LAYER_DOODADS, 0, from, to);
    edCmd_t const *cmd = Ed_UndoCmd();
    T_ASSERT(cmd && cmd->path.count == 2);
    T_EQ(TP_Rebuilt(12, 12, 17, 15), 24u); /* cells 14-17 where it stood, 12-15 where it stands */
    T_EQ(TP_All(), 24u);
    T_EQ(TP_At(12, 12), (W3_PATH_WALL & ~WC3_PATH_UNBUILDABLE) | WC3_PATH_BLIGHTED); /* red over the blight of (3, 3) */
    T_EQ(TP_At(15, 15), W3_PATH_WALL & ~WC3_PATH_UNBUILDABLE); /* where they overlap, the wall it is now */
    T_ASSERT(TP_At(16, 12) == WC3_PATH_UNSWIMMABLE && TP_At(17, 15) == WC3_PATH_UNSWIMMABLE); /* the ground again */
    uint8_t *moved = TP_Copy();
    T_NOT_NULL(moved);
    Ed_Undo();
    T_EQ(TP_All(), 0u);
    Ed_Redo();
    T_ASSERT(TP_Same(moved));

    Ed_Delete(LAYER_DOODADS, 1); /* the bridge: deep water where it cleared the cells */
    cmd = Ed_UndoCmd();
    T_ASSERT(cmd && cmd->path.count == 1);
    T_EQ(TP_Rebuilt(22, 22, 25, 25), 16u);
    T_EQ(TP_All(), 40u);
    T_ASSERT(TP_At(22, 22) == (WC3_PATH_UNBUILDABLE | WC3_PATH_UNWALKABLE) && TP_At(25, 25) == TP_At(22, 22));
    Ed_Undo();
    T_ASSERT(TP_Same(moved));

    FOR_LOOP(i, 3) { /* XBar, Zzzz and XNon */
        Ed_Delete(LAYER_DOODADS, 2);
        cmd = Ed_UndoCmd();
        T_ASSERT(cmd && cmd->kind == CMD_DELETE && !cmd->path.count && !cmd->path.cells);
    }
    T_EQ(ARRAY_COUNT(Ed_List(LAYER_DOODADS)->recs), 2u);
    float const unit[2] = { Ed_Pos(LAYER_UNITS, 0)[0], Ed_Pos(LAYER_UNITS, 0)[1] }, there[2] = { 0, -64 };
    Ed_Move(LAYER_UNITS, 0, unit, there);
    cmd = Ed_UndoCmd();
    T_ASSERT(cmd && cmd->layer == LAYER_UNITS && !cmd->path.count);
    T_ASSERT(TP_Same(moved));
    free(moved);
    ex.Shutdown();
}

/* The tables are the edition's: Reign of Chaos's War3.mpq makes Lgrs unbuildable and LSha -0.5 tiles, The Frozen
 * Throne's War3x.mpq replaces Terrain.slk and Water.slk whole with Lgrs buildable and LSha -0.75; the doodads' tables
 * and textures come from War3.mpq in both. */
TEST(editor, pathing_follows_the_edition) {
    static struct {
        cstring_t expansion;
        float water;
        uint8_t grass, water_cell; /* Lgrs's flags; cell (22, 20) nearest (6, 5) */
    } const editions[] = {
        { "0", -0.5f, WC3_PATH_UNBUILDABLE, WC3_PATH_UNBUILDABLE | WC3_PATH_UNWALKABLE }, /* 60 deep */
        { "1", -0.75f, 0, WC3_PATH_UNBUILDABLE },                                         /* 28 deep: shallow */
    };
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    FOR_LOOP(i, sizeof(editions) / sizeof(*editions)) {
        Cvar_Set("fs_expansion", editions[i].expansion);
        if (!TP_Open(&ex)) {
            ex.Shutdown();
            continue;
        }
        T_EQ(ed.doc.pathing.water, editions[i].water);
        T_ASSERT(!ed.doc.pathing.impassable);
        T_ASSERT(ed.doc.pathing.tiles[0] == 0 && ed.doc.pathing.tiles[1] == editions[i].grass);
        TP_Stroke(-128, -256); /* vertex (3, 2), on Lgrs */
        T_EQ(TP_At(12, 8), WC3_PATH_UNSWIMMABLE | editions[i].grass);
        TP_Stroke(128, 128);
        T_EQ(TP_At(22, 20), editions[i].water_cell);
        T_EQ(TP_At(22, 22), 0); /* the bridge clears in both */
        ex.Shutdown();
    }
    Cvar_Set("fs_expansion", "0");
}

/* A map whose war3map.wpm is not as large as its terrain keeps its pathing as read: the codec fixture's 5 by 5 vertices
 * hold 8 by 8 cells, not 16 by 16. Its edits change no cell and keep none for undo. */
TEST(editor, pathing_that_does_not_fit_stays_as_read) {
    TE_Begin(NULL);
    editorExport_t const ex = GetEditorAPI(&te_import);
    T_ASSERT(ex.Init("Maps\\Codec\\RoC.w3m"));
    T_ASSERT(ed.doc.open && !ed.doc.repath && ed.doc.wpm);
    if (!ed.doc.wpm) {
        ex.Shutdown();
        return;
    }
    T_ASSERT(ed.doc.wpm->width == 8 && ed.doc.wpm->height == 8);
    uint8_t cells[64];
    memcpy(cells, ed.doc.wpm->cells, sizeof(cells));
    edCmd_t const *cmd = TP_Stroke(0, 0);
    T_ASSERT(cmd && !cmd->path.count && !cmd->path.cells);
    float const from[2] = { Ed_Pos(LAYER_DOODADS, 1)[0], Ed_Pos(LAYER_DOODADS, 1)[1] }, to[2] = { 0, 0 };
    Ed_Move(LAYER_DOODADS, 1, from, to);
    cmd = Ed_UndoCmd();
    T_ASSERT(cmd && !cmd->path.count);
    T_ASSERT(!memcmp(cells, ed.doc.wpm->cells, sizeof(cells)));
    ex.Shutdown();
}
