/*
 * test_editor_far.c - the viewport's draw distance (games/warcraft-3/editor/ed_view.c's Ed_FarPlane,
 * docs/editor/draw-distance.md) with test_editor.h's hand, in each edition: whatever the view's distance and angle,
 * every corner of the map lies inside the view's depth, so the far plane never cuts the map; a camera's own far
 * clipping stays the game's default. The pathing maps Maps\Editor\Pathing.w3m and .w3x reach -512..512.
 */
#include "test_editor.h"
#include "games/warcraft-3/editor/ed_control.h"
#include "games/warcraft-3/editor/ed_region.h"

static struct {
    cstring_t expansion, map;
} const tf_editions[] = {
    { "0", TE_PATHING },
    { "1", TE_PATHING_TFT },
};

/* Views of a camera: the wheel's farthest zoom, a cinematic's long shot and a nearly level look across the map. */
static w3cCamera_t const tf_views[] = {
    { .target = { 0, 0 }, .rotation = 90, .aoa = 304, .distance = 4000, .fov = 70 },
    { .target = { 400, -400 }, .rotation = 45, .aoa = 304, .distance = 9000, .fov = 70 },
    { .target = { -500, 500 }, .rotation = 200, .aoa = 350, .distance = 6000, .fov = 70 },
};

/* How many of the map's four corners are in front of the camera and before its far plane (clip z within w). */
static uint32_t TF_CornersInDepth(void) {
    mat4_t const *m = &ed.view.viewProjectionMatrix;
    float r[4];
    uint32_t count = 0;
    Ed_MapRect(r);
    FOR_LOOP(i, 4) {
        float const x = r[(i & 1) * 2], y = r[(i >> 1) * 2 + 1];
        float const z = m->v[2] * x + m->v[6] * y + m->v[14], w = m->v[3] * x + m->v[7] * y + m->v[15];
        count += w > 0 && z <= w;
    }
    return count;
}

static void TF_Step(void) {
    if (!ed.doc.open || !te.renders) return;
    if (te.stage > 0 && te.stage <= sizeof(tf_views) / sizeof(*tf_views)) T_EQ(TF_CornersInDepth(), 4u);
    if (te.stage < sizeof(tf_views) / sizeof(*tf_views)) {
        Ed_SetView(&tf_views[te.stage++]);
        return;
    }
    if (te.stage++ == sizeof(tf_views) / sizeof(*tf_views)) {
        w3cCamera_t cam;
        Ed_ViewCamera(&cam);
        T_EQ((int)cam.farz, 5000); /* a camera made from the view keeps the game's far clipping */
        TE_Close();
    }
}

TEST(editor, the_far_plane_lies_behind_the_whole_map) {
    FOR_LOOP(e, sizeof(tf_editions) / sizeof(*tf_editions)) {
        TE_Begin(TF_Step);
        Cvar_Set("fs_expansion", tf_editions[e].expansion);
        TE_Run(tf_editions[e].map);
        T_EQ(te.stage, (uint32_t)(sizeof(tf_views) / sizeof(*tf_views) + 1));
    }
    Cvar_Set("fs_expansion", "0");
}
