/*
 * test_editor_pathview.c - the View menu's Pathing over the whole map, with its legend (games/warcraft-3/editor/
 * ed_pathview.c, docs/editor/pathing-view.md), with test_editor.h's hand, in each edition, on the pathing maps: 8 by 8
 * tiles around the world's origin, 32 by 32 cells, every one made impassable here so each run is one row's band.
 */
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_control.h"
#include "games/warcraft-3/common/terrain.h"

#define TV_NEAR 2000.0f // world units; a camera distance that shows the whole map: a cell is about 12 pixels
#define TV_FAR 4000.0f  // world units; the farthest zoom
#define TV_AWAY 6000.0f // world units; how far south of the map the far camera's target lies, beyond the old reach
#define TV_SIDE 32u     // cells; the fixture's war3map.wpm is (9 - 1) * 4 on a side
#define TV_LEVEL 290.0f // degrees; the far camera's angle about x, 20 down from the horizon, as a map camera may look

static struct {
    cstring_t expansion, map;
    char tag;
} const tv_editions[] = {
    { "0", TE_PATHING, 'R' },
    { "1", TE_PATHING_TFT, 'X' },
};

static struct {
    uint32_t ed, base, near, far;
} tv;

static cstring_t TV_T(cstring_t text) {
    static char out[4][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tv_editions[tv.ed].tag, out[next++ % 4], ED_MAX_STRING);
}

/* The legend's four texts: World Editor's name of the view and of each tint. */
static uint32_t TV_Legend(void) {
    static cstring_t const texts[] = { "Unpassierbar-#", "Nicht bebaubar-#", "Verseuchung-#" };
    uint32_t n = TE_Find(tv.ed ? "Wegfindung-X" : "Wege & Pfade-R") != NULL;
    FOR_LOOP(i, sizeof(texts) / sizeof(*texts)) n += TE_Find(TV_T(texts[i])) != NULL;
    return n;
}

/* At each camera the frame is drawn without the view and with it: the polygons it adds are its runs. Near the map
 * every band of cells is drawn; from a camera looking almost level at the map from 6000 units south of it, past
 * the 5000 the view used to reach from the camera's target, it is drawn too, in coarser bands. The legend shows only
 * while the view does. */
static void TV_Step(void) {
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !te.renders || !ed.doc.wpm) break;
        T_ASSERT(ed.doc.wpm->width == TV_SIDE && ed.doc.wpm->height == TV_SIDE);
        memset(ed.doc.wpm->cells, WC3_PATH_UNWALKABLE, TV_SIDE * TV_SIDE);
        ed.layers[LAYER_PATHING] = false;
        T_ASSERT(Ed_SetCamera(0, 0, TV_NEAR));
        te.wait = 1, te.stage++;
        break;
    case 1:
    case 3:
        T_EQ(TV_Legend(), 0u);
        tv.base = te.fills, ed.layers[LAYER_PATHING] = true, te.wait = 1, te.stage++;
        break;
    case 2:
        tv.near = te.fills - tv.base;
        T_ASSERT(tv.near >= TV_SIDE / 2 && tv.near <= TV_SIDE);
        T_EQ(TV_Legend(), 4u);
        T_ASSERT(Ed_SetCamera(0, -512 - TV_AWAY, TV_FAR));
        ed.cam.angles.x = TV_LEVEL;
        ed.layers[LAYER_PATHING] = false, te.wait = 1, te.stage++;
        break;
    case 4:
        tv.far = te.fills - tv.base;
        T_ASSERT(tv.far > 0 && tv.far < tv.near);
        T_EQ(TV_Legend(), 4u);
        ed.layers[LAYER_PATHING] = false;
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_pathview, the_pathing_view_covers_the_whole_map_with_a_legend) {
    FOR_LOOP(e, sizeof(tv_editions) / sizeof(*tv_editions)) {
        tv.ed = e;
        TE_Begin(TV_Step);
        Cvar_Set("fs_expansion", tv_editions[e].expansion);
        TE_Run(tv_editions[e].map);
        T_EQ(te.stage, 5u);
    }
    Cvar_Set("fs_expansion", "0");
}
