/*
 * test_editor_symcentre.c - the Symmetry tool about a centre picked with the eyedropper (games/warcraft-3/editor/
 * ed_symcentre.c, ed_sym.c, docs/editor/symmetry.md), in each edition, on the pathing maps: 9 by 9 vertices from
 * -512 to 512, the map's centre vertex 4 at 0, 0. The centre snaps to the nearest vertex; a mirror about it copies
 * the part's vertices and objects, leaves out what lands off the map and keeps what stands where no copy lands;
 * Reset Symmetry Centre goes back to the map's. The eyedropper takes a press on the map and keeps the armed mode.
 */
#include <math.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_sym.h"
#include "games/warcraft-3/editor/ed_unit.h"
#include "games/warcraft-3/editor/ed_view.h"

#define SC_SIDE 9      // vertices; the pathing map's side
#define SC_NEAR 0.01f  // world units; how far a copy may stand from where the test works out it stands
#define SC_HEIGHT 0x2100 // a vertex's height in the test's pattern: ground zero (0x2000) and a step per vertex

static cstring_t const sc_editions[][2] = { { "0", TE_PATHING }, { "1", TE_PATHING_TFT } };

/* The footmen the test places for player 0: one in the part, one off-axis in the rest where the copy lands, one past
 * the copy's reach, and one whose copy would land off the map. */
static float const sc_feet[][2] = { { -448, -64 }, { -128, 64 }, { 300, 64 }, { -320, 200 } };

/* A vertex's height through memcpy: war3map.w3e's vertices follow its header unaligned, and a uint16_t read in place
 * was UBSan's "load of misaligned address" whenever the buffer landed on an odd address (docs/sanitizers.md). */
static uint8_t *SC_Field(uint32_t x, uint32_t y) { return Ed_Vert(Ed_Verts(), x, y) + offsetof(w3eVertex_t, height); }
static uint16_t SC_Height(uint32_t x, uint32_t y) { uint16_t h; memcpy(&h, SC_Field(x, y), sizeof(h)); return h; }
static uint16_t SC_SetHeight(uint32_t x, uint32_t y, uint16_t h) { memcpy(SC_Field(x, y), &h, sizeof(h)); return h; }

static int32_t SC_FootAt(float x, float y) {
    edList_t const *list = Ed_List(LAYER_UNITS);
    FOR_LOOP(i, ARRAY_COUNT(list->recs)) {
        dooUnit_t const *u = &((dooUnit_t const *)list->recs)[i];
        if (u->id == FS_SLKKey("hXft") && fabsf(u->pos[0] - x) <= SC_NEAR && fabsf(u->pos[1] - y) <= SC_NEAR) return (int32_t)i;
    }
    return -1;
}

/* The centre picked at vertex 2, 4 (-256, 0) from a point off it, Mirror left | right from the left: the part is
 * columns 0 to 2, copied onto 4 to 2; columns 5 to 8 keep their heights; the footman at -128 is replaced by the
 * copy of the one at -384 (none), the one at 300 stays, the part's footmen are copied to -64 and -192. */
static void SC_Mirror(void) {
    int32_t half[2];
    uint16_t before[SC_SIDE][SC_SIDE];
    FOR_LOOP(y, SC_SIDE) FOR_LOOP(x, SC_SIDE) before[y][x] = SC_SetHeight(x, y, (uint16_t)(SC_HEIGHT + 16 * x + y));
    T_ASSERT(Ed_UnitChoose(FS_SLKKey("hXft"), 0));
    FOR_LOOP(i, sizeof(sc_feet) / sizeof(*sc_feet)) T_ASSERT(Ed_UnitPlaceTurned(sc_feet[i][0], sc_feet[i][1], &(float){ 0 }));
    edu.object = -1;
    T_ASSERT(!Ed_SymCentre(700, 0)); /* off the map */
    T_ASSERT(Ed_SymCentre(-230, 40));
    T_ASSERT(Ed_SymCentreHalf(half) && half[0] == 4 && half[1] == 8);
    T_ASSERT(Ed_SymApply(SYM_MIRROR_X, -400, 0));
    FOR_LOOP(y, SC_SIDE) {
        FOR_LOOP(x, 3) T_EQ(SC_Height(4 - x, y), before[y][x]);
        for (uint32_t x = 5; x < SC_SIDE; x++) T_EQ(SC_Height(x, y), before[y][x]);
    }
    T_ASSERT(SC_FootAt(-448, -64) >= 0 && SC_FootAt(-64, -64) >= 0);   /* in the part, and its copy */
    T_ASSERT(SC_FootAt(-320, 200) >= 0 && SC_FootAt(-192, 200) >= 0);  /* -320's copy is -192: on the map */
    T_ASSERT(SC_FootAt(-128, 64) < 0);                                 /* where the copies land: removed */
    T_ASSERT(SC_FootAt(300, 64) >= 0);                                 /* past their reach: kept */
}

/* Mirror left | right from the right about the same centre: the part is columns 2 to 8, whose copies land on
 * columns 2 to -4, so columns 0 and 1 take columns 4 and 3, and the copy of 300 (at -812) is left out. */
static void SC_Wide(void) {
    uint16_t before[SC_SIDE][SC_SIDE];
    FOR_LOOP(y, SC_SIDE) FOR_LOOP(x, SC_SIDE) before[y][x] = SC_Height(x, y);
    T_ASSERT(Ed_SymApply(SYM_MIRROR_X, 300, 0));
    FOR_LOOP(y, SC_SIDE) T_ASSERT(SC_Height(0, y) == before[y][4] && SC_Height(1, y) == before[y][3]);
    T_ASSERT(SC_FootAt(300, 64) >= 0 && SC_FootAt(-812, 64) < 0);
}

TEST(editor_symcentre, symmetry_mirrors_about_a_picked_centre_and_leaves_out_what_lands_off_the_map) {
    FOR_LOOP(e, sizeof(sc_editions) / sizeof(*sc_editions)) {
        TE_Begin(NULL);
        Cvar_Set("fs_expansion", sc_editions[e][0]);
        editorExport_t const ex = GetEditorAPI(&te_import);
        T_ASSERT(ex.Init(sc_editions[e][1]));
        if (ed.doc.open && ed.doc.w3e && ed.doc.w3e->width == SC_SIDE) {
            int32_t half[2];
            T_ASSERT(!Ed_SymCentreHalf(half) && half[0] == 8 && half[1] == 8); /* the map's middle, vertex 4 */
            SC_Mirror();
            SC_Wide();
            Ed_SymCentreReset();
            T_ASSERT(!Ed_SymCentreHalf(half) && half[0] == 8);
        } else T_ASSERT(!"the pathing map did not open at 9 by 9 vertices");
        ex.Shutdown();
    }
    Cvar_Set("fs_expansion", "0");
}

static uint32_t sc_ran;

/* The eyedropper from Mirror left | right armed: a press on the map at -230, 40 picks vertex 2, 4 and leaves the
 * mirror armed; Escape puts both away; ed_symmetry centre sets the centre and resets it, as the command buffer runs
 * a bridge request's lines. */
static void SC_Step(void) {
    int32_t half[2];
    struct nk_vec2 at;
    if (Cvar_Integer("sc_done", 0) != (int)sc_ran || !ed.doc.open) return;
    switch (te.stage) {
    case 0:
        Ed_SymArm(SYM_MIRROR_X), Ed_SymPickArm();
        T_ASSERT(Ed_SymPicking() && Ed_SymArmed());
        if (!Ed_Project(-230, 40, ed.re->GetHeightAtPoint(-230, 40), &at)) break;
        TE_Down(at.x, at.y), te.release = true, te.stage++;
        break;
    case 1:
        if (Ed_SymPicking()) break;
        T_ASSERT(Ed_SymCentreHalf(half) && half[0] == 4 && half[1] == 8);
        T_ASSERT(Ed_SymArmed()); /* the mode waits for the press that copies */
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 2:
        T_ASSERT(!Ed_SymArmed());
        Cbuf_AddText("ed_symmetry centre 300 -260\nset sc_done 1\n"), sc_ran = 1, te.stage++;
        break;
    case 3:
        T_ASSERT(Ed_SymCentreHalf(half) && half[0] == 12 && half[1] == 4); /* vertex 6, 2: 256, -256 */
        Cbuf_AddText("ed_symmetry centre reset\nset sc_done 2\n"), sc_ran = 2, te.stage++;
        break;
    case 4:
        T_ASSERT(!Ed_SymCentreHalf(half) && half[0] == 8 && half[1] == 8);
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_symcentre, the_eyedropper_picks_the_centre_and_keeps_the_armed_mode) {
    FOR_LOOP(e, sizeof(sc_editions) / sizeof(*sc_editions)) {
        sc_ran = 0;
        TE_Begin(SC_Step);
        Cvar_Set("fs_expansion", sc_editions[e][0]);
        Cvar_Set("sc_done", "0");
        TE_Run(sc_editions[e][1]);
        T_EQ(te.stage, 5u);
    }
    Cvar_Set("fs_expansion", "0");
}
