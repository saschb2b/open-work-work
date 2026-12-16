/* The camera just north of an offscreen region can project its south edge past the range of Nuklear's
 * signed short points. A pan then flashed the entire tint across the map. A region crossing the eye plane
 * still has a visible part when zoomed in. Exercise both through the editor's actual overlay pass. */
#include "test_editor.h"
#include "games/warcraft-3/editor/ed_grid.h"
#include "games/warcraft-3/editor/ed_region.h"
#include <limits.h>

static void TRC_Step(void) {
    if (!ed.doc.open) return;
    switch (te.stage) {
    case 0:
        ed.cam.pos = (vec2_t){ -128, 2496 };
        ed.cam.dist = 1650;
        te.stage++;
        break;
    case 1: {
        struct nk_vec2 south;
        T_ASSERT(Ed_Project(0, -256, 0, &south));
        T_ASSERT(south.y > SHRT_MAX);
        T_EQ(te.fills, Ed_GridDrawn()->shades);
        T_EQ(te.strokes, 1u); /* only the minimap's camera */
        ed.cam.pos = (vec2_t){ -128, 320 };
        ed.cam.dist = 400;
        te.stage++;
        break;
    }
    case 2: {
        struct nk_vec2 p;
        T_ASSERT(!Ed_Project(0, -256, 0, &p));
        T_ASSERT(Ed_Project(-128, 256, 0, &p));
        T_ASSERT(p.y > 0 && p.y < ed.window.height);
        T_ASSERT(te.fills > Ed_GridDrawn()->shades);
        T_ASSERT(te.strokes > 1);
        ed.cam.pos = (vec2_t){ 0, 0 };
        ed.cam.dist = 1650;
        te.stage++;
        break;
    }
    case 3:
        T_EQ(te.fills - Ed_GridDrawn()->shades, 2u);
        T_EQ(te.strokes, 3u); /* the two region outlines and the minimap's camera */
        T_ASSERT(TE_Find("Region 000") && TE_Find("Region 001"));
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_region_clip, panning_past_a_region_keeps_only_its_visible_part) {
    FOR_LOOP(e, 2) {
        TE_Begin(TRC_Step);
        Cvar_Set("fs_expansion", e ? "1" : "0");
        TE_Run(e ? TE_PATHING_TFT : TE_PATHING);
        T_EQ(te.stage, 4u);
    }
    Cvar_Set("fs_expansion", "0");
}
