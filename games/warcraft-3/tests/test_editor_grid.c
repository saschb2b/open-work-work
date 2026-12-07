/*
 * test_editor_grid.c - the View menu's Grid and Camera Bounds and the shaded border (games/warcraft-3/editor/ed_grid.c,
 * docs/editor/grid.md) with test_editor.h's hand, in each edition, on the pathing maps: 8 by 8 tiles of flat ground
 * around the world's origin, given margins and camera bounds of the test's own.
 */
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_control.h"
#include "games/warcraft-3/editor/ed_grid.h"

#define TR_DIST 2000.0f // world units; a camera distance that shows the whole map: a tile is 49 pixels at its target
#define TR_NEAR 800.0f  // world units; one near enough for the small grid: its 32 units are 30 pixels

static struct {
    cstring_t expansion, map;
    char tag;
} const tr_editions[] = {
    { "0", TE_PATHING, 'R' },
    { "1", TE_PATHING_TFT, 'X' },
};

static uint32_t tr_ed;

static cstring_t TR_T(cstring_t text) {
    static char out[4][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tr_editions[tr_ed].tag, out[next++ % 4], ED_MAX_STRING);
}

/* Margins of 1, 2, 1 and 3 tiles (left, right, bottom, top) leave a playable area 5 tiles wide and 4 high; the
 * camera's rectangle is 4 tiles wide and 3 high, on tile lines. */
static void TR_Bounds(void) {
    static int32_t const margins[4] = { 1, 2, 1, 3 };
    static float const camera[4] = { -256, -256, 256, 128 };
    T_ASSERT(ed.doc.w3i != NULL);
    if (!ed.doc.w3i) return;
    memcpy(ed.doc.w3i->margins, margins, sizeof(margins)), memcpy(ed.doc.w3i->camera, camera, sizeof(camera));
    T_ASSERT(Ed_SetCamera(0, 0, TR_DIST));
}

/* No grid: the border's four sides shaded in pieces of four tiles and the playable area outlined tile by tile. The
 * View menu shows World Editor's texts; Medium there draws a line on every tile line, Camera Bounds the camera's
 * rectangle. Small is too fine from here and draws the medium grid, near the ground its own; Large every fourth
 * line; None takes the lines away again. */
static void TR_Step(void) {
    edGridDrawn_t const *d = Ed_GridDrawn();
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !te.renders) break;
        TR_Bounds(), te.wait = 1, te.stage++;
        break;
    case 1:
        T_ASSERT(d->step == 0 && d->lines == 0);
        T_EQ(d->shades, 8u);          /* each side two pieces */
        T_ASSERT(te.fills >= 8u);
        T_EQ(d->segs, 2u * 5 + 2 * 4); /* the playable area's outline */
        if (TE_Click(TR_T("Ansicht-#"))) te.stage++;
        break;
    case 2:
        if (!TE_Find(TR_T("Raster-#"))) break;
        T_ASSERT(TE_Find(TR_T("Nichts-#")) && TE_Find(TR_T("Groß-#")) && TE_Find(TR_T("Klein-#")));
        T_ASSERT(TE_Find(TR_T("Kameragrenzen-#")) != NULL);
        T_ASSERT(TE_Click(TR_T("Mittel-#")));
        te.wait = 1, te.stage++;
        break;
    case 3:
        T_ASSERT(d->step == 128);
        T_EQ(d->lines, 18u); /* nine each way */
        T_EQ(d->segs, 18u + 18 * 8);
        T_ASSERT(TE_Click(TR_T("Kameragrenzen-#")));
        te.wait = 1, te.stage++;
        break;
    case 4:
        T_EQ(d->segs, 18u + 18 * 8 + 2 * 4 + 2 * 3);
        TE_Key(SDLK_ESCAPE, 0), Ed_SetGrid(GRID_SMALL, false), te.wait = 1, te.stage++;
        break;
    case 5:
        T_ASSERT(d->step == 128 && d->lines == 18);
        T_ASSERT(Ed_SetCamera(0, 0, TR_NEAR));
        te.wait = 1, te.stage++;
        break;
    case 6:
        T_ASSERT(d->step == 32);
        T_EQ(d->lines, 66u);
        T_ASSERT(Ed_SetCamera(0, 0, TR_DIST));
        Ed_SetGrid(GRID_LARGE, false), te.wait = 1, te.stage++;
        break;
    case 7:
        T_ASSERT(d->step == 512);
        T_EQ(d->lines, 6u);
        T_EQ(d->segs, 18u + 6 * 8);
        Ed_SetGrid(GRID_NONE, false), te.wait = 1, te.stage++;
        break;
    case 8:
        T_ASSERT(d->step == 0 && d->lines == 0);
        T_EQ(d->segs, 18u);
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor, grid_and_bounds_follow_the_view_menu_and_the_border_is_shaded) {
    FOR_LOOP(e, sizeof(tr_editions) / sizeof(*tr_editions)) {
        tr_ed = e;
        TE_Begin(TR_Step);
        Cvar_Set("fs_expansion", tr_editions[e].expansion);
        TE_Run(tr_editions[e].map);
        T_EQ(te.stage, 9u);
    }
    Cvar_Set("fs_expansion", "0");
    Ed_SetGrid(GRID_NONE, false);
}
