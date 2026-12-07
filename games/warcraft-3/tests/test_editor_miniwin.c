/*
 * test_editor_miniwin.c - the minimap window (games/warcraft-3/editor/ed_miniwin.c, docs/editor/minimap-window.md)
 * with test_editor.h's hand, in each edition, on the pathing maps; and the minimap picture's two mappings
 * (games/warcraft-3/common/w3_minimap.c) on a terrain of the test's own. The stand-in for Nuklear's device keeps
 * what the editor hands it as a picture.
 */
#include <math.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_control.h"
#include "games/warcraft-3/editor/ed_miniwin.h"
#include "games/warcraft-3/common/w3_minimap.h"

#define TW_TEX 9001  // the texture id the stand-in gives the picture: past every id the stand-in renderer gives (64)
#define TW_NEAR 1.0f // world units; float error through the picture's scale and back. The pointer is on whole window
                     // pixels, so the test presses picture pixels that are multiples of 4: three window pixels

static struct {
    cstring_t expansion, map;
    char tag;
} const tw_editions[] = {
    { "0", TE_PATHING, 'R' },
    { "1", TE_PATHING_TFT, 'X' },
};

/* The running test: its edition, the builds once the map is up, and what the stand-in was handed since. */
static struct {
    uint32_t ed, base, uploads, width, height, id;
} tw;

uint32_t EdGL_Picture(uint32_t id, uint8_t const *rgba, uint32_t width, uint32_t height) {
    T_ASSERT(rgba != NULL);
    tw.uploads++, tw.width = width, tw.height = height, tw.id = id;
    return TW_TEX;
}

static cstring_t TW_T(cstring_t text) {
    static char out[4][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tw_editions[tw.ed].tag, out[next++ % 4], ED_MAX_STRING);
}

/* Where the window draws the picture; false while it does not. */
static bool TW_Picture(struct nk_rect *at) {
    FOR_LOOP(i, te.num_images) if (te.images[i].id == TW_TEX) return *at = te.images[i].rect, true;
    return false;
}

/* The window pixel of a picture pixel. */
static struct nk_vec2 TW_At(struct nk_rect at, float px, float py) {
    return nk_vec2(at.x + px * at.w / W3_MINIMAP_SIZE, at.y + py * at.h / W3_MINIMAP_SIZE);
}

/* Whether the camera's target is what a picture pixel shows, or the map's edge where that is off the map. */
static bool TW_CameraOn(float px, float py) {
    float world[2], map[4];
    T_ASSERT(W3_MinimapWorld(ed.doc.w3e, ed.doc.w3i, (float[2]){ px, py }, world));
    Ed_MapRect(map);
    FOR_LOOP(i, 2) world[i] = MAX(map[i], MIN(world[i], map[i + 2]));
    return fabsf(ed.cam.pos.x - world[0]) <= TW_NEAR && fabsf(ed.cam.pos.y - world[1]) <= TW_NEAR;
}

/* The window with World Editor's title shows the picture, built once and not again frame after frame; the view's
 * outline lies around the camera's target. A press on the picture puts the camera there and a drag takes it along,
 * also when the pointer leaves the picture; released, the pointer moves it no more. An edit, and its undo, each build
 * the picture once more, into the same texture. */
static void TW_Step(void) {
    static float const from[2] = { 0, 0 }, to[2] = { 64, 64 };
    struct nk_rect at = { 0 };
    struct nk_vec2 p;
    float pts[8], mid[2], target[2] = { ed.cam.pos.x, ed.cam.pos.y };
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !te.renders || !TW_Picture(&at)) break;
        T_ASSERT(TE_Find(TW_T("Minikarte-#")) != NULL);
        T_ASSERT(at.w == ED_MINI_SIDE && at.h == ED_MINI_SIDE && at.x >= 0 && at.y + at.h <= TE_WINDOW_H);
        T_ASSERT(tw.uploads >= 1 && tw.width == W3_MINIMAP_SIZE && tw.height == W3_MINIMAP_SIZE);
        tw.base = Ed_MiniBuilds(), tw.uploads = 0, te.wait = 3, te.stage++;
        break;
    case 1:
        T_EQ(Ed_MiniBuilds(), tw.base);
        T_ASSERT(Ed_MiniView(pts) && W3_MinimapPoint(ed.doc.w3e, ed.doc.w3i, target, mid));
        T_ASSERT(MIN(pts[0], pts[6]) < mid[0] && mid[0] < MAX(pts[2], pts[4]));
        T_ASSERT(MIN(pts[1], pts[3]) < mid[1] && mid[1] < MAX(pts[5], pts[7]));
        T_ASSERT(pts[2] - pts[0] > pts[4] - pts[6]); /* the far side of the view is the wider one */
        T_ASSERT(TW_Picture(&at) && !TW_CameraOn(96, 152));
        p = TW_At(at, 96, 152);
        TE_Down(p.x, p.y), te.wait = 1, te.stage++;
        break;
    case 2:
        T_ASSERT(TW_CameraOn(96, 152));
        T_ASSERT(ed.drag == DRAG_NONE && TW_Picture(&at));
        p = TW_At(at, 160, 120);
        TE_Move(p.x, p.y), te.wait = 1, te.stage++;
        break;
    case 3:
        T_ASSERT(TW_CameraOn(160, 120) && TW_Picture(&at));
        TE_Move(at.x + at.w + 40, at.y + at.h / 2), te.wait = 1, te.stage++; /* off the picture, over the map */
        break;
    case 4:
        T_ASSERT(TW_Picture(&at) && TW_CameraOn((at.w + 40) * W3_MINIMAP_SIZE / at.w, W3_MINIMAP_SIZE / 2.0f));
        TE_Up(), te.stage++;
        break;
    case 5:
        T_ASSERT(TW_Picture(&at));
        p = TW_At(at, 30, 30);
        TE_Move(p.x, p.y), te.wait = 1, te.stage++;
        break;
    case 6:
        T_ASSERT(!TW_CameraOn(30, 30));
        T_EQ(Ed_MiniBuilds(), tw.base);
        Ed_Move(LAYER_DOODADS, 0, from, to), te.wait = 1, te.stage++;
        break;
    case 7:
        T_EQ(Ed_MiniBuilds(), tw.base + 1);
        T_ASSERT(tw.uploads == 1 && tw.id == TW_TEX);
        Ed_Undo(), te.wait = 2, te.stage++;
        break;
    case 8:
        T_EQ(Ed_MiniBuilds(), tw.base + 2);
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor, minimap_window_shows_the_view_and_moves_the_camera) {
    FOR_LOOP(e, sizeof(tw_editions) / sizeof(*tw_editions)) {
        tw = (__typeof__(tw)){ .ed = e };
        TE_Begin(TW_Step);
        Cvar_Set("fs_expansion", tw_editions[e].expansion);
        TE_Run(tw_editions[e].map);
        T_EQ(te.stage, 9u);
    }
    Cvar_Set("fs_expansion", "0");
}

/* A terrain 8 tiles a side around the origin with margins of 1, 2, 1 and 3 tiles: the playable area is 5 tiles wide
 * and 4 high, so the picture spans it across (51.2 pixels a tile) and leaves 26 pixels above and below (51 a tile). */
TEST(editor, minimap_points_and_world_positions_map_both_ways) {
    static w3eFile_t const e = { .width = 9, .height = 9, .center = { -512, -512 } };
    static w3iFile_t const i = { .margins = { 1, 2, 1, 3 } }, none = { .margins = { 4, 4, 0, 0 } };
    float out[2];
    T_ASSERT(W3_MinimapPoint(&e, &i, (float[2]){ -64, -128 }, out)); /* the playable area's middle */
    T_ASSERT(fabsf(out[0] - 128) <= 0.01f && fabsf(out[1] - 128) <= 0.01f);
    T_ASSERT(W3_MinimapPoint(&e, &i, (float[2]){ -384, 128 }, out)); /* its north-west corner */
    T_ASSERT(fabsf(out[0]) <= 0.01f && fabsf(out[1] - 26) <= 0.01f);
    T_ASSERT(W3_MinimapWorld(&e, &i, (float[2]){ 256, 230 }, out)); /* its south-east corner */
    T_ASSERT(fabsf(out[0] - 256) <= 0.01f && fabsf(out[1] + 384) <= 0.01f);
    T_ASSERT(W3_MinimapWorld(&e, &i, (float[2]){ 128, 128 }, out));
    T_ASSERT(fabsf(out[0] + 64) <= 0.01f && fabsf(out[1] + 128) <= 0.01f);
    T_ASSERT(!W3_MinimapPoint(&e, &none, (float[2]){ 0, 0 }, out) && !W3_MinimapWorld(&e, &none, out, out));
}
