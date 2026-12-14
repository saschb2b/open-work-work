/*
 * test_editor_symfacing.c - the Symmetry tool keeping the facing of what World Editor places at BuildingAngle
 * (games/warcraft-3/editor/ed_sym.c, docs/editor/symmetry.md), in each edition, on the pathing maps: 9 by 9 vertices
 * around 0, 0. The fixture tables make hXbl a building, iXpm an item and hXft a unit; BuildingAngle is 270 in Reign
 * of Chaos and 180 in The Frozen Throne (resources-src/EditorData), the facing the palette gives the first two.
 */
#include <math.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_sym.h"
#include "games/warcraft-3/editor/ed_unit.h"

#define TF_NEAR 0.01f  // world units; how far a copy may stand from where the test works out it stands
#define TF_TURN 0.001f // radians; how far a facing may differ from the one worked out
#define TF_UNIT 1.0f   // radians; the unit's facing, which a copy mirrors or turns

static struct {
    cstring_t expansion, map;
    float facing; /* BuildingAngle, radians */
} const tf_editions[] = {
    { "0", TE_PATHING, 3 * (float)M_PI / 2 },
    { "1", TE_PATHING_TFT, (float)M_PI },
};

/* The building, item and unit the test places for player 0 in the lower left quarter. */
static struct {
    cstring_t id;
    float at[2];
    bool kept; /* faces BuildingAngle in every copy */
} const tf_objs[] = {
    { "hXbl", { -256, -320 }, true },
    { "iXpm", { -320, -128 }, true },
    { "hXft", { -192, -192 }, false },
};

static float TF_Turn(float a, float b) { return fabsf(remainderf(a - b, 2 * (float)M_PI)); }

/* The unit record of an id standing at x, y; NULL for none. */
static dooUnit_t const *TF_At(cstring_t id, float x, float y) {
    edList_t const *list = Ed_List(LAYER_UNITS);
    FOR_LOOP(i, ARRAY_COUNT(list->recs)) {
        dooUnit_t const *u = &((dooUnit_t const *)list->recs)[i];
        if (u->id == FS_SLKKey(id) && fabsf(u->pos[0] - x) <= TF_NEAR && fabsf(u->pos[1] - y) <= TF_NEAR) return u;
    }
    return NULL;
}

/* Each object placed, then a symmetry from the lower left: every copy of the building and the item faces
 * BuildingAngle as the original does, the unit's faces the mirrored or turned way. dx, dy: the copy's point as signs
 * of the original's; mirror: the copy's facing is the original's mirrored about that axis, else turned by turn. */
static void TF_Check(edSymMode_t mode, float dx, float dy, float turn, float facing) {
    float at[sizeof(tf_objs) / sizeof(*tf_objs)][2]; /* where each stands: a building snaps to the pathing cells */
    FOR_LOOP(i, sizeof(tf_objs) / sizeof(*tf_objs)) {
        edList_t const *list = Ed_List(LAYER_UNITS);
        T_ASSERT(Ed_UnitChoose(FS_SLKKey(tf_objs[i].id), 0));
        T_ASSERT(Ed_UnitPlaceTurned(tf_objs[i].at[0], tf_objs[i].at[1], tf_objs[i].kept ? NULL : &(float){ TF_UNIT }));
        memcpy(at[i], ((dooUnit_t const *)list->recs)[ARRAY_COUNT(list->recs) - 1].pos, sizeof(at[i]));
    }
    T_ASSERT(Ed_SymApply(mode, -300, -300));
    FOR_LOOP(i, sizeof(tf_objs) / sizeof(*tf_objs)) {
        dooUnit_t const *u = TF_At(tf_objs[i].id, at[i][0] * dx, at[i][1] * dy);
        T_NOT_NULL(u);
        if (!u) continue;
        float const want = tf_objs[i].kept ? facing : mode == SYM_MIRROR_Y ? -TF_UNIT : TF_UNIT + turn;
        T_ASSERT(TF_Turn(u->angle, want) < TF_TURN);
    }
}

TEST(editor_symfacing, symmetry_keeps_building_item_facings_and_turns_units) {
    FOR_LOOP(e, sizeof(tf_editions) / sizeof(*tf_editions)) {
        TE_Begin(NULL);
        Cvar_Set("fs_expansion", tf_editions[e].expansion);
        editorExport_t const ex = GetEditorAPI(&te_import);
        T_ASSERT(ex.Init(tf_editions[e].map));
        if (ed.doc.open) {
            TF_Check(SYM_MIRROR_Y, 1, -1, 0, tf_editions[e].facing);
            Ed_Undo();
            TF_Check(SYM_POINT, -1, -1, (float)M_PI, tf_editions[e].facing);
        }
        ex.Shutdown();
    }
    Cvar_Set("fs_expansion", "0");
}
