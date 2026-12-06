/*
 * test_editor_regionprops.c - a region's and a camera's properties opened from the view (ed_region.c, ed_camera.c,
 * ed_objprops.c; docs/editor/regions-and-cameras.md) with test_editor.h's hand, in each edition, on the pathing maps
 * (two regions, two cameras): a double click inside a region opens RegionPropsDialog and one on a camera's marker
 * CameraPropsDialog, as one on a unit opens its properties, and the Edit menu's Edit Properties does the same for the
 * selected one. Neither makes an edit or leaves a drag behind.
 */
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_doodad.h"
#include "games/warcraft-3/editor/ed_region.h"

static struct {
    cstring_t expansion, map;
    char tag;
} const tq_editions[] = {
    { "0", TE_PATHING, 'R' },
    { "1", TE_PATHING_TFT, 'X' },
};

static uint32_t tq_ed; /* the edition of the running test */

static cstring_t TQ_T(cstring_t text) {
    static char out[4][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tq_editions[tq_ed].tag, out[next++ % 4], ED_MAX_STRING);
}

/* Where the test clicks for a layer: the middle of region 0, camera 0's target. */
static bool TQ_At(edLayer_t layer, struct nk_vec2 *p) {
    if (layer == LAYER_CAMERAS) {
        w3cCamera_t const *c = (w3cCamera_t const *)Ed_List(LAYER_CAMERAS)->recs;
        return Ed_Project(c->target[0], c->target[1], 0, p);
    }
    float const *r = ((w3rRegion_t const *)Ed_List(LAYER_REGIONS)->recs)->rect;
    return Ed_Project((r[0] + r[2]) * 0.5f, (r[1] + r[3]) * 0.5f, 0, p);
}

/* One layer over eight stages from base, its palette shown by key: a click selects the record there (the region on
 * top), a second press with SDL's count of 2 opens its dialog (it opened nothing), Escape closes it; then the Edit menu's
 * Edit Properties opens it again (the item was grey for a region or a camera). No edit and no drag is left. */
static void TQ_Layer(uint32_t base, edLayer_t layer, SDL_Keycode key, edDialog_t dialog) {
    struct nk_vec2 p;
    switch (te.stage - base) {
    case 0: if (ed.doc.open) TE_Key(key, 0), te.stage++; break;
    case 1: if (TQ_At(layer, &p)) TE_Down(p.x, p.y), TE_Up(), te.stage++; break;
    case 2:
        T_ASSERT(ed.sel.layer == layer && ed.sel.index >= 0 && ed.dialog == DLG_NONE);
        if (TQ_At(layer, &p)) TE_DoubleClick(p.x, p.y), TE_Up(), te.stage++;
        break;
    case 3:
        T_EQ(ed.dialog, dialog);
        T_EQ(ed.drag, DRAG_NONE);
        if (TE_Find(TQ_T("Abbrechen-#"))) TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 4:
        T_ASSERT(ed.dialog == DLG_NONE && ed.sel.layer == layer && ed.sel.index >= 0);
        if (TE_Click(TQ_T("Bearbeiten-#"))) te.stage++;
        break;
    case 5:
        T_ASSERT(!TE_Grey(TQ_T("Eigenschaften bearbeiten-# ...")));
        if (TE_Click(TQ_T("Eigenschaften bearbeiten-# ..."))) te.stage++;
        break;
    case 6:
        T_EQ(ed.dialog, dialog);
        if (TE_Find(TQ_T("Abbrechen-#"))) TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 7:
        T_ASSERT(ed.dialog == DLG_NONE && !ed.doc.count && !Ed_Dirty());
        te.stage++;
        break;
    }
}

static void TQ_Step(void) {
    if (te.stage < 8) TQ_Layer(0, LAYER_REGIONS, SDLK_r, DLG_REGION);
    else if (te.stage < 16) TQ_Layer(8, LAYER_CAMERAS, SDLK_c, DLG_CAMERA);
    else if (te.stage == 16) TE_Close(), te.stage++;
}

TEST(editor, a_double_click_on_a_region_or_camera_opens_its_properties) {
    FOR_LOOP(e, sizeof(tq_editions) / sizeof(*tq_editions)) {
        tq_ed = e;
        TE_Begin(TQ_Step);
        Cvar_Set("fs_expansion", tq_editions[e].expansion);
        TE_Run(tq_editions[e].map);
        T_EQ(te.stage, 17u);
    }
    Cvar_Set("fs_expansion", "0");
}
