/*
 * test_editor_clickhelp.c - World Editor's click helpers (games/warcraft-3/editor/ed_clickhelp.c,
 * docs/editor/click-helpers.md) with test_editor.h's hand, in each edition. The fixtures' data is no retail file's
 * and differs per edition:
 *   - Doodads.slk useClickHelper: XRoc in Reign of Chaos, XTft in The Frozen Throne (XRoc 0 there);
 *   - UI\WorldEditData.txt: ClickHelper Objects\Test\RandomObject.mdl at ClickHelperScale 0.35 in ClickHelperColor
 *     90,10,220,130 (A,R,G,B); The Frozen Throne's StartLocation.mdl at 0.6 in 120,200,30,60.
 * The pathing maps place none of the two, so the test makes its first doodad one of them. Covered: a flagged type's
 * placement gets one more entity, the helper's model on its position at the helper's scale and colour; a type
 * without the flag gets none; a click on it picks the placement; the View menu's switch, with the editor's own text,
 * takes the helper away and brings it back.
 */
#include "test_editor.h"
#include "games/warcraft-3/editor/ed_models.h"

static struct {
    cstring_t expansion, map, flagged, plain, model;
    float scale;
    color32_t color;
    char tag;
} const th_editions[] = {
    { "0", TE_PATHING, "XRoc", "XFix", "Objects\\Test\\RandomObject.mdl", 0.35f, { 10, 220, 130, 90 }, 'R' },
    { "1", TE_PATHING_TFT, "XTft", "XRoc", "Objects\\Test\\StartLocation.mdl", 0.6f, { 200, 30, 60, 120 }, 'X' },
};

static uint32_t th_ed, th_base; /* the edition; the entities the map draws before a helper stands on it */

static cstring_t TH_T(cstring_t text) {
    static char out[ED_MAX_STRING];
    return TE_Tagged(text, th_editions[th_ed].tag, out, sizeof(out));
}

/* The map's first doodad becomes a type the pathing maps do not place. A test's shortcut past the Doodad palette,
 * which lists neither type on this map's tileset. */
static void TH_Become(cstring_t id) { ((dooDoodad_t *)Ed_List(LAYER_DOODADS)->recs)[0].id = FS_SLKKey(id); }

/* The frame's helper entities; *out the last one. */
static uint32_t TH_Helpers(renderEntity_t const **out) {
    uint32_t count = 0;
    FOR_LOOP(i, te.num_ents) {
        if (strcmp(TE_ModelName(te.ents[i].model), th_editions[th_ed].model) || !te.ents[i].tint_valid) continue;
        *out = &te.ents[i], count++;
    }
    return count;
}

static void TH_Step(void) {
    renderEntity_t const *h = NULL;
    float const *pos = ed.doc.open ? Ed_Pos(LAYER_DOODADS, 0) : NULL;
    struct nk_vec2 p;
    edPick_t pick = { 0, -1 };
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !te.num_ents) break;
        T_EQ(TH_Helpers(&h), 0u);
        TH_Become(th_editions[th_ed].plain), te.stage++;
        break;
    case 1:
        th_base = te.num_ents;
        T_EQ(TH_Helpers(&h), 0u); /* a type without the flag */
        TH_Become(th_editions[th_ed].flagged), te.stage++;
        break;
    case 2:
        T_EQ(TH_Helpers(&h), 1u);
        T_EQ(te.num_ents, th_base + 1);
        if (!h) break;
        T_ASSERT(h->origin.x == pos[0] && h->origin.y == pos[1] && h->origin.z == pos[2]);
        T_ASSERT(h->scale == th_editions[th_ed].scale && !memcmp(&h->tint, &th_editions[th_ed].color, sizeof(h->tint)));
        /* the helper is the nearest entity on its spot, and picks its placement */
        T_ASSERT(h->number && Ed_Project(pos[0], pos[1], pos[2], &p) && Ed_PickModel(p.x, p.y, &pick));
        T_ASSERT(pick.layer == LAYER_DOODADS && pick.index == 0);
        if (TE_Click(TH_T("Ansicht-#"))) te.stage++;
        break;
    case 3:
        if (!TE_Click("Click Helpers")) break; /* the editor's own text, of no edition */
        te.stage++;
        break;
    case 4:
        if (TH_Helpers(&h)) break;
        T_EQ(te.num_ents, th_base);
        TE_Click("Click Helpers"), te.stage++; /* the menu is still open: ticked again */
        break;
    case 5:
        if (!TH_Helpers(&h)) break;
        T_EQ(te.num_ents, th_base + 1);
        TE_Key(SDLK_ESCAPE, 0), TE_Close(), te.stage++;
        break;
    }
}

TEST(editor, click_helpers_stand_on_the_types_that_ask_for_one) {
    FOR_LOOP(e, sizeof(th_editions) / sizeof(*th_editions)) {
        th_ed = e;
        TE_Begin(TH_Step);
        Cvar_Set("fs_expansion", th_editions[e].expansion);
        TE_Run(th_editions[e].map);
        T_EQ(te.stage, 6u);
    }
    Cvar_Set("fs_expansion", "0");
}
