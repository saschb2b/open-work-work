/*
 * test_editor_clipterrain.c - terrain on the clipboard (games/warcraft-3/editor/ed_clipterrain.c,
 * docs/editor/clipboard.md), by mouse and keys on the pathing map of each edition: under the Terrain palette a
 * selection rectangle takes the vertices under it with the footman standing there, Ctrl+C copies both, Rotate Paste
 * 90 CW puts them down turned about the vertex nearest the footman, snapped to the vertex nearest the pointer, as one
 * edit the Edit menu names with the edition's WESTRING_UNDO_PASTE_TERRAIN; its Undo gives the vertices back. Under
 * the Doodad palette the same rectangle copies no terrain.
 */
#include <math.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_clip.h"
#include "games/warcraft-3/editor/ed_clipterrain.h"
#include "games/warcraft-3/editor/ed_doodad.h"
#include "games/warcraft-3/editor/ed_select.h"
#include "games/warcraft-3/editor/ed_unit.h"

#define CTR_SIDE 9           // vertices; the pathing map's side, vertex 0 at world -512, one per 128 units
#define CTR_MARK 0x2000      // a vertex's height word the test starts from (ground level); plus 16 x + y, so each differs
#define CTR_TURN 0.001f      // radians; how far a facing may differ from the one worked out

static struct { cstring_t expansion, map; char tag; } const ctr_editions[] = {
    { "0", TE_PATHING, 'R' },
    { "1", TE_PATHING_TFT, 'X' },
};

/* The rectangle the test draws, world corners; it holds vertices 1 to 3 across and 1 to 2 up, and the footman on
 * vertex 2, 2, which a paste turns about. The click puts that vertex on 5, 5, the nearest to the pointer. */
static float const ctr_from[2] = { -400, -400 }, ctr_to[2] = { -100, -200 }, ctr_foot[2] = { -256, -256 }, ctr_at[2] = { 140, 110 };
#define CTR_X0 1 // the rectangle's first and last vertex across and up
#define CTR_X1 3
#define CTR_Y0 1
#define CTR_Y1 2
#define CTR_PIVOT 2 // the footman's vertex, across and up
#define CTR_PASTE 5 // where the paste puts it, across and up
#define CTR_OBJS 2u // the objects the rectangle holds: the footman and one of the pathing map's doodads

static struct {
    uint32_t ed, base;
    uint8_t *verts; /* the marked vertices before the paste */
} ctr;

static uint8_t const *CTR_Vert(uint8_t const *verts, int32_t x, int32_t y) { return verts + (y * CTR_SIDE + x) * Ed_VertSize(); }
static uint32_t CTR_Units(void) { return ARRAY_COUNT(Ed_List(LAYER_UNITS)->recs); }

static bool CTR_Click(cstring_t text) {
    char tagged[ED_MAX_STRING];
    return TE_Click(TE_Tagged(text, ctr_editions[ctr.ed].tag, tagged, sizeof(tagged)));
}

static struct nk_vec2 CTR_At(float const at[2]) {
    struct nk_vec2 p = { 0, 0 };
    T_ASSERT(Ed_Project(at[0], at[1], ed.re->GetHeightAtPoint(at[0], at[1]), &p));
    return p;
}

/* Every vertex a different height word, written straight into the map: the test's terrain, not an edit. */
static void CTR_Mark(void) {
    FOR_LOOP(y, CTR_SIDE) FOR_LOOP(x, CTR_SIDE) {
        uint8_t *v = Ed_Vert(Ed_Verts(), (uint32_t)x, (uint32_t)y);
        uint16_t const h = (uint16_t)(CTR_MARK + 16 * x + y);
        v[0] = (uint8_t)h, v[1] = (uint8_t)(h >> 8);
    }
    free(ctr.verts);
    ctr.verts = TE_Copy();
}

/* The paste turned 90 degrees clockwise about the pivot, (dx, dy) -> (dy, -dx), from vertex PASTE, PASTE: each copied
 * vertex there, every other as it was, and the footman's copy on the pasted pivot facing a quarter turn less. */
static void CTR_CheckPaste(void) {
    dooUnit_t const *u = &((dooUnit_t const *)Ed_List(LAYER_UNITS)->recs)[ctr.base];
    uint8_t target[CTR_SIDE][CTR_SIDE] = { { 0 } };
    for (int32_t y = CTR_Y0; y <= CTR_Y1; y++) for (int32_t x = CTR_X0; x <= CTR_X1; x++) {
        int32_t const tx = CTR_PASTE + (y - CTR_PIVOT), ty = CTR_PASTE - (x - CTR_PIVOT);
        T_ASSERT(!memcmp(CTR_Vert(Ed_Verts(), tx, ty), CTR_Vert(ctr.verts, x, y), Ed_VertSize()));
        target[ty][tx] = 1;
    }
    FOR_LOOP(y, CTR_SIDE) FOR_LOOP(x, CTR_SIDE) if (!target[y][x]) T_ASSERT(!memcmp(CTR_Vert(Ed_Verts(), x, y), CTR_Vert(ctr.verts, x, y), Ed_VertSize()));
    T_EQ(CTR_Units(), ctr.base + 1);
    T_ASSERT(fabsf(u->pos[0] - (-512 + 128 * CTR_PASTE)) < 0.01f && fabsf(u->pos[1] - (-512 + 128 * CTR_PASTE)) < 0.01f);
    T_ASSERT(fabsf(remainderf(u->angle + (float)M_PI / 2, 2 * (float)M_PI)) <= CTR_TURN);
}

static void CTR_Step(void) {
    float const facing = 0;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !te.renders) break;
        CTR_Mark();
        T_ASSERT(Ed_UnitChoose(FS_SLKKey("hXft"), 0) && Ed_UnitPlaceTurned(ctr_foot[0], ctr_foot[1], &facing));
        edu.object = -1, ed.brush.tool = -1, edd.palette = PALETTE_TERRAIN;
        Ed_SelNone();
        TE_Down(CTR_At(ctr_from).x, CTR_At(ctr_from).y), te.stage++;
        break;
    case 1: T_EQ(ed.drag, DRAG_SELECT); TE_Move(CTR_At(ctr_to).x, CTR_At(ctr_to).y), te.stage++; break;
    case 2: TE_Up(), te.stage++; break;
    case 3: /* the footman, the main object, and the map's doodad beside it */
        T_ASSERT(ed.sel.layer == LAYER_UNITS && ed.sel.index == (int32_t)CTR_Units() - 1 && Ed_SelCount() == CTR_OBJS);
        T_ASSERT(Ed_ClipTerrSelected());
        TE_Key(SDLK_c, KMOD_LCTRL), te.stage++;
        break;
    case 4:
        T_ASSERT(Ed_ClipTerrHas() && Ed_ClipCount() == CTR_OBJS);
        if (CTR_Click("Bearbeiten-#")) te.stage++;
        break;
    case 5: if (CTR_Click("Um 90 Grad rechts gedreht einfügen-#")) te.stage++; break;
    case 6:
        ctr.base = CTR_Units();
        TE_Down(CTR_At(ctr_at).x, CTR_At(ctr_at).y), te.release = true, te.stage++;
        break;
    case 7:
        if (CTR_Units() == ctr.base) break;
        CTR_CheckPaste();
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 8: if (CTR_Click("Bearbeiten-#")) te.stage++; break;
    case 9: if (CTR_Click("Rückgängig-#: Gelände einfügen-#")) te.stage++; break;
    case 10: /* one Undo: the vertices as marked, the copy gone */
        T_ASSERT(!memcmp(Ed_Verts(), ctr.verts, Ed_VertBytes()));
        T_EQ(CTR_Units(), ctr.base);
        edd.palette = PALETTE_DOODADS;
        TE_Down(CTR_At(ctr_from).x, CTR_At(ctr_from).y), te.stage++;
        break;
    case 11: TE_Move(CTR_At(ctr_to).x, CTR_At(ctr_to).y), te.stage++; break;
    case 12: TE_Up(), te.stage++; break;
    case 13: /* the Doodad palette's rectangle takes the two objects and no vertices */
        T_EQ(Ed_SelCount(), CTR_OBJS);
        T_ASSERT(!Ed_ClipTerrSelected());
        Ed_CmdCopy();
        T_ASSERT(!Ed_ClipTerrHas() && Ed_ClipCount() == CTR_OBJS);
        while (ed.doc.done) Ed_Undo();
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_clipterrain, copy_under_the_terrain_palette_pastes_the_vertices_turned_and_snapped) {
    FOR_LOOP(e, sizeof(ctr_editions) / sizeof(*ctr_editions)) {
        ctr.ed = e, ctr.base = 0;
        TE_Begin(CTR_Step);
        Cvar_Set("fs_expansion", ctr_editions[e].expansion);
        TE_Run(ctr_editions[e].map);
        T_EQ(te.stage, 14u);
    }
    free(ctr.verts), ctr.verts = NULL;
    Cvar_Set("fs_expansion", "0");
}
