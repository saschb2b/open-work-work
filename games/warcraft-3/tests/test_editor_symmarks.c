/*
 * test_editor_symmarks.c - the Symmetry tool copying regions and cameras (games/warcraft-3/editor/ed_sym.c,
 * docs/editor/symmetry.md), in each edition, on the pathing maps: 9 by 9 vertices around 0, 0. A region or camera of
 * the part is copied mirrored or turned with a name of its own; one outside the part is removed unless the map's
 * script names it (gg_rct_Used here), and the status bar says what stayed. The whole symmetry undoes in one step.
 */
#include <math.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/common/w3_regions.h"
#include "games/warcraft-3/editor/ed_region.h"
#include "games/warcraft-3/editor/ed_sym.h"
#include "games/warcraft-3/editor/ed_trigger_local.h"

#define TM_NEAR 0.01f // world units, or degrees; how far a copy may lie from where the test works it out
#define TM_SCRIPT "function UseIt takes nothing returns nothing\ncall RemoveRect(gg_rct_Used)\nendfunction\n"

static cstring_t const tm_editions[][2] = { { "0", TE_PATHING }, { "1", TE_PATHING_TFT } };

/* The regions the test places: Base in the left half and the lower left quarter, the others outside both; Base 2's
 * name is free once it is removed, Used stays for the script. */
static struct {
    cstring_t name;
    float rect[4];
} const tm_regions[] = {
    { "Base", { -320, -320, -192, -128 } },
    { "Base 2", { 192, 192, 320, 320 } },
    { "Used", { 128, -256, 256, -128 } },
};

static w3rRegion_t const *TM_Region(cstring_t name) {
    w3rFile_t const *w3r = ed.doc.place[LAYER_REGIONS];
    FOR_EACH_ARRAY(w3rRegion_t, r, w3r->regions) if (r->name && !strcmp(r->name, name)) return r;
    return NULL;
}
static w3cCamera_t const *TM_Camera(cstring_t name) {
    w3cFile_t const *w3c = ed.doc.place[LAYER_CAMERAS];
    FOR_EACH_ARRAY(w3cCamera_t, c, w3c->cameras) if (c->name && !strcmp(c->name, name)) return c;
    return NULL;
}
static bool TM_Rect(w3rRegion_t const *r, float l, float b, float rt, float t) {
    float const want[4] = { l, b, rt, t };
    FOR_LOOP(i, 4) if (!r || fabsf(r->rect[i] - want[i]) > TM_NEAR) return false;
    return true;
}

/* The regions, a camera in the part (Cam, turned 30 degrees) and one outside (Far), and the triggers as a map with
 * only custom script code naming Used has them. */
static void TM_Setup(void) {
    w3cCamera_t view, c;
    FOR_LOOP(l, 2) /* the map's own regions and cameras out of the way, so what stays is counted */
        for (uint32_t i = ARRAY_COUNT(Ed_List(LAYER_REGIONS + l)->recs); i-- > 0;) Ed_Delete(LAYER_REGIONS + l, i);
    FOR_LOOP(i, sizeof(tm_regions) / sizeof(*tm_regions)) {
        w3rRegion_t r;
        T_ASSERT(W3_NewRegion(ed.doc.place[LAYER_REGIONS], "Region", tm_regions[i].rect, &r));
        free(r.name), r.name = W3_StrDup(tm_regions[i].name);
        T_ASSERT(Ed_Place(LAYER_REGIONS, &r));
    }
    Ed_ViewCamera(&view);
    FOR_LOOP(i, 2) {
        T_ASSERT(W3_NewCamera(ed.doc.place[LAYER_CAMERAS], "Camera", &view, &c));
        free(c.name), c.name = W3_StrDup(i ? "Far" : "Cam");
        c.target[0] = i ? 300 : -256, c.target[1] = i ? 0 : -200, c.rotation = 30;
        T_ASSERT(Ed_Place(LAYER_CAMERAS, &c));
    }
    T_ASSERT(!Ed_TrigEnsure()); /* the pathing map has no war3map.wtg: the script is the test's own */
    free(edt.t.code), edt.have = true, edt.t.wct = 1, ARRAY_COUNT(edt.t.code) = sizeof(TM_SCRIPT);
    T_NOT_NULL(edt.t.code = malloc(sizeof(TM_SCRIPT)));
    if (edt.t.code) memcpy(edt.t.code, TM_SCRIPT, sizeof(TM_SCRIPT));
}

/* Rotate Terrain (180) from the left half: Base and Cam turned half way, Used kept, Base 2 and Far removed. */
static void TM_Point(void) {
    w3rRegion_t const *copy;
    T_ASSERT(Ed_SymApply(SYM_POINT, -300, -300));
    T_ASSERT(TM_Rect(TM_Region("Base"), -320, -320, -192, -128));
    T_ASSERT(TM_Rect(copy = TM_Region("Base 2"), 192, 128, 320, 320));
    T_ASSERT(copy && copy->index != TM_Region("Base")->index && copy->index != TM_Region("Used")->index);
    T_ASSERT(TM_Rect(TM_Region("Used"), 128, -256, 256, -128));
    T_EQ(ARRAY_COUNT(((w3rFile_t *)ed.doc.place[LAYER_REGIONS])->regions), 3u);
    w3cCamera_t const *cam = TM_Camera("Cam 2");
    T_NOT_NULL(cam);
    T_ASSERT(cam && fabsf(cam->target[0] - 256) < TM_NEAR && fabsf(cam->target[1] - 200) < TM_NEAR);
    T_ASSERT(cam && fabsf(cam->rotation - 210) < TM_NEAR);
    T_ASSERT(TM_Camera("Cam") && !TM_Camera("Far"));
    T_EQ(ARRAY_COUNT(((w3cFile_t *)ed.doc.place[LAYER_CAMERAS])->cameras), 2u);
    T_ASSERT(strstr(ed.status, "kept 1 regions and cameras") != NULL);
}

/* Rotate Terrain (90, 4 quarters) from the lower left quarter: three copies of Base, each its own name, a quarter
 * turn's copy as high as Base is wide. */
static void TM_Rotate(void) {
    T_ASSERT(Ed_SymApply(SYM_ROTATE_4, -300, -300));
    T_ASSERT(TM_Rect(TM_Region("Base 2"), 128, -320, 320, -192));
    T_ASSERT(TM_Rect(TM_Region("Base 3"), 192, 128, 320, 320));
    T_ASSERT(TM_Rect(TM_Region("Base 4"), -320, 192, -128, 320));
    T_ASSERT(TM_Region("Used") && TM_Camera("Cam 4") && !TM_Camera("Cam 5"));
}

TEST(editor_symmarks, symmetry_copies_regions_and_cameras_and_keeps_those_the_script_names) {
    FOR_LOOP(e, sizeof(tm_editions) / sizeof(*tm_editions)) {
        TE_Begin(NULL);
        Cvar_Set("fs_expansion", tm_editions[e][0]);
        editorExport_t const ex = GetEditorAPI(&te_import);
        T_ASSERT(ex.Init(tm_editions[e][1]));
        if (ed.doc.open && ed.doc.place[LAYER_REGIONS] && ed.doc.place[LAYER_CAMERAS]) {
            TM_Setup();
            uint32_t const done = ed.doc.done;
            TM_Point();
            Ed_Undo();
            T_EQ(ed.doc.done, done);
            T_ASSERT(TM_Region("Base 2") && TM_Camera("Far") && !TM_Camera("Cam 2"));
            T_ASSERT(TM_Rect(TM_Region("Base 2"), 192, 192, 320, 320));
            TM_Rotate();
        } else T_ASSERT(!"the pathing map holds no war3map.w3r or war3map.w3c");
        ex.Shutdown();
    }
    Cvar_Set("fs_expansion", "0");
}
