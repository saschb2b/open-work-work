/*
 * test_editor_viewsel.c - the Edit menu's View Selection (games/warcraft-3/editor/ed_viewsel.c,
 * docs/editor/view-selection.md) with test_editor.h's hand, in each edition: the item shows World Editor's text and
 * its key and is greyed with nothing selected; a click on it brings a selected unit to the middle of the view at the
 * zoom the view has; Home brings a region to the middle at one distance from far out and from close in, all of it
 * inside the window, also in a turned view; a camera comes to the middle by its target. The pathing maps
 * Maps\Editor\Pathing.w3m and .w3x hold units, two regions and two cameras.
 */
#include <math.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_region.h"

static struct {
    cstring_t expansion, map;
    char tag;
} const tv_editions[] = {
    { "0", TE_PATHING, 'R' },
    { "1", TE_PATHING_TFT, 'X' },
};

static uint32_t tv_ed;
static float tv_fit; /* the distance the first View Selection gave the region */

static cstring_t TV_T(cstring_t text) {
    static char out[4][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tv_editions[tv_ed].tag, out[next++ % 4], ED_MAX_STRING);
}

/* The view somewhere else, dist away, with a record selected. */
static void TV_Select(edLayer_t layer, float dist) {
    ed.sel = (edPick_t){ layer, 0 };
    ed.cam.pos = (vec2_t){ 300, -200 }, ed.cam.dist = dist;
}

/* Whether the view's target is the middle of region 0 and its four corners are inside the window. */
static bool TV_RegionShown(void) {
    float const *r = Ed_Pos(LAYER_REGIONS, 0);
    float pts[8];
    if (ed.cam.pos.x != (r[0] + r[2]) / 2 || ed.cam.pos.y != (r[1] + r[3]) / 2 || !Ed_GroundRect(r, pts)) return false;
    FOR_LOOP(i, 4) if (pts[i * 2] < 0 || pts[i * 2] > TE_WINDOW_W || pts[i * 2 + 1] < 0 || pts[i * 2 + 1] > TE_WINDOW_H) return false;
    return true;
}

static void TV_Step(void) {
    static w3cCamera_t const turned = { .target = { -300, 200 }, .rotation = 30, .aoa = 290, .distance = 3000, .fov = 70 };
    float const *unit = ed.doc.open ? Ed_Pos(LAYER_UNITS, 0) : NULL, *cam = ed.doc.open ? Ed_Pos(LAYER_CAMERAS, 0) : NULL;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !te.renders) break;
        TV_Select(LAYER_UNITS, 2000);
        if (TE_Click(TV_T("Bearbeiten-#"))) te.stage++;
        break;
    case 1:
        if (!TE_Find(TV_T("Auswahl ansehen-#"))) break;
        T_ASSERT(TE_Find(TV_T("POS1-#")) && !TE_Grey(TV_T("Auswahl ansehen-#")));
        T_ASSERT(ed.cam.pos.x != unit[0] || ed.cam.pos.y != unit[1]);
        TE_Click(TV_T("Auswahl ansehen-#")), te.stage++;
        break;
    case 2:
        if (TE_Find(TV_T("Auswahl ansehen-#"))) break; /* the menu closes */
        T_ASSERT(ed.cam.pos.x == unit[0] && ed.cam.pos.y == unit[1] && ed.cam.dist == 2000);
        TV_Select(LAYER_REGIONS, 4000), TE_Key(SDLK_HOME, 0), te.stage++;
        break;
    case 3:
        T_ASSERT(TV_RegionShown() && ed.cam.dist < 4000 && ed.cam.dist > 400);
        tv_fit = ed.cam.dist;
        TV_Select(LAYER_REGIONS, 400), TE_Key(SDLK_HOME, 0), te.stage++;
        break;
    case 4:
        T_ASSERT(TV_RegionShown() && ed.cam.dist == tv_fit);
        Ed_SetView(&turned), TE_Key(SDLK_HOME, 0), te.stage++;
        break;
    case 5:
        T_ASSERT(TV_RegionShown() && ed.cam.dist != 3000);
        TV_Select(LAYER_CAMERAS, 1234), TE_Key(SDLK_HOME, 0), te.stage++;
        break;
    case 6:
        T_ASSERT(ed.cam.pos.x == cam[0] && ed.cam.pos.y == cam[1] && ed.cam.dist == 1234);
        TV_Select(LAYER_UNITS, 1234), ed.sel.index = -1;
        TE_Key(SDLK_HOME, 0), te.stage++; /* nothing selected: the key does nothing */
        break;
    case 7:
        T_ASSERT(ed.cam.pos.x == 300 && ed.cam.pos.y == -200);
        if (TE_Click(TV_T("Bearbeiten-#"))) te.stage++;
        break;
    case 8:
        if (!TE_Find(TV_T("Auswahl ansehen-#"))) break;
        T_ASSERT(TE_Grey(TV_T("Auswahl ansehen-#")));
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 9:
        if (TE_Find(TV_T("Auswahl ansehen-#"))) break;
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor, view_selection_brings_the_selection_into_view) {
    FOR_LOOP(e, sizeof(tv_editions) / sizeof(*tv_editions)) {
        tv_ed = e;
        TE_Begin(TV_Step);
        Cvar_Set("fs_expansion", tv_editions[e].expansion);
        TE_Run(tv_editions[e].map);
        T_EQ(te.stage, 10u);
    }
    Cvar_Set("fs_expansion", "0");
}
