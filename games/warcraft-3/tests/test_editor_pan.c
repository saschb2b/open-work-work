/*
 * test_editor_pan.c - panning the viewport by dragging (games/warcraft-3/editor/ed_pan.c, docs/editor/viewport-pan.md)
 * with test_editor.h's hand, in each edition: the ground point a button went down on is under the pointer when the
 * right or middle drag ends, at the opening view, zoomed out in a view turned and tilted by a camera, with several pointer moves in
 * one frame, and on ground that lies above zero. The pathing maps Maps\Editor\Pathing.w3m and .w3x are 1024 units
 * wide; the stand-in ground is a level plane that goes on past them.
 */
#include <math.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_region.h"

#define TP_SLOP 0.5f     // world units; how far the grabbed point may sit from the pointer after a drag (float error)
#define TP_HILL 240.0f   // world units; the raised stand-in ground's height

/* An edition's fs_expansion and pathing map, and the height of its stand-in ground. */
static struct {
    cstring_t expansion, map;
    float ground;
} const tp_editions[] = {
    { "0", TE_PATHING, 0 },
    { "1", TE_PATHING_TFT, TP_HILL },
};

static uint32_t tp_ed; /* the edition of the running test */
static vec3_t tp_grab; /* the ground under the last press */
static vec2_t tp_cam;  /* the camera's target at that press */

static float TP_Height(float x, float y) { return (void)x, (void)y, tp_editions[tp_ed].ground; }

/* The level ground at the edition's height under a window pixel, as test_editor.c's stand-in meets it at zero. */
static bool TP_Trace(viewDef_t const *view, float x, float y, vec3_t *point) {
    mat4_t inv;
    float const nx = x / TE_WINDOW_W * 2 - 1, ny = 1 - y / TE_WINDOW_H * 2, z = tp_editions[tp_ed].ground;
    Matrix4_inverse(&view->viewProjectionMatrix, &inv);
    vec3_t const a = Matrix4_multiply_vector3(&inv, &(vec3_t){ nx, ny, 0 });
    vec3_t const b = Matrix4_multiply_vector3(&inv, &(vec3_t){ nx, ny, 1 });
    if (fabsf(b.z - a.z) < 1e-6f) return false;
    float const t = (z - a.z) / (b.z - a.z);
    *point = (vec3_t){ a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, z };
    return true;
}

/* A button down on the map at a window pixel, the ground under it and the camera kept. */
static void TP_Grab(float x, float y, uint8_t button) {
    T_ASSERT(TP_Trace(&ed.view, x, y, &tp_grab));
    tp_cam = ed.cam.pos;
    TE_Press(x, y, button, 1);
}

/* The grabbed ground is under the pointer in the frame just drawn, and the camera went with it. */
static void TP_Held(float x, float y) {
    vec3_t now;
    T_ASSERT(TP_Trace(&ed.view, x, y, &now));
    T_ASSERT(fabsf(now.x - tp_grab.x) <= TP_SLOP && fabsf(now.y - tp_grab.y) <= TP_SLOP);
    T_ASSERT(ed.cam.pos.x != tp_cam.x && ed.cam.pos.y != tp_cam.y);
}

/* A right drag at the opening view; a camera's view, turned 30 degrees, steeper and 3000 units away, dragged with the
 * middle button over two pointer moves in one frame; a left drag on bare ground draws the selection rectangle
 * (docs/editor/selection.md) and leaves the camera where it is. */
static void TP_Step(void) {
    static w3cCamera_t const turned = { .target = { 64, -32 }, .rotation = 30, .aoa = 300, .distance = 3000, .fov = 70 };
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !te.renders) break;
        TP_Grab(400, 300, SDL_BUTTON_RIGHT), te.stage++;
        break;
    case 1: T_EQ(ed.drag, DRAG_PAN); TE_Move(700, 450), te.stage++; break;
    case 2:
        TP_Held(700, 450);
        TE_Up(), Ed_SetView(&turned), te.stage++;
        break;
    case 3: TP_Grab(800, 500, SDL_BUTTON_MIDDLE), te.stage++; break;
    case 4: TE_Move(650, 380), TE_Move(500, 350), te.stage++; break;
    case 5:
        TP_Held(500, 350);
        T_ASSERT(ed.cam.dist == 3000 && Ed_List(LAYER_UNITS) && ed.sel.index < 0);
        TE_Up(), te.stage++;
        break;
    case 6: TP_Grab(300, 600, SDL_BUTTON_LEFT), te.stage++; break; /* off the map's 1024 units: nothing to pick */
    case 7: T_EQ(ed.drag, DRAG_SELECT); TE_Move(360, 520), te.stage++; break;
    case 8:
        T_ASSERT(ed.cam.pos.x == tp_cam.x && ed.cam.pos.y == tp_cam.y);
        TE_Up(), TE_Close(), te.stage++;
        break;
    }
}

TEST(editor, a_drag_keeps_the_grabbed_ground_under_the_pointer) {
    FOR_LOOP(e, sizeof(tp_editions) / sizeof(*tp_editions)) {
        tp_ed = e;
        TE_Begin(TP_Step);
        re.GetHeightAtPoint = TP_Height, re.TraceLocation = TP_Trace;
        Cvar_Set("fs_expansion", tp_editions[e].expansion);
        TE_Run(tp_editions[e].map);
        T_EQ(te.stage, 9u);
    }
    Cvar_Set("fs_expansion", "0");
}
