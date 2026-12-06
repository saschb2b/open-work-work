/*
 * ed_keypan.c - panning the viewport with the arrow keys (docs/editor/viewport-keys.md): while an arrow is held the
 * camera's target moves that way on the screen, up being away from the viewer however the view is turned, at a speed
 * that follows the zoom; Shift makes it faster. World Editor 1.29.2 names the same commands (WESTRING_WECOMMAND_
 * CAMERA_TRANSLATE_UP to _LEFT and _FAST_UP to _FAST_LEFT). TODO: its keys for them and its speeds are in World
 * Editor.exe, not in its data; the arrows, Shift and the speeds here are not compared.
 */
#include "ed_keypan.h"
#include "ed_control.h"
#include "ed_object.h"
#include <math.h>

#define ED_KEYPAN_SPEED 0.6f // of the camera's distance, a second; the view moves about a third of its width a second
                             // at any zoom: fast enough to cross it, slow enough to stop on a spot
#define ED_KEYPAN_FAST 3.0f  // times that speed while Shift is held: a 256-tile map's side in about 10 s zoomed out

/* The arrow keys and where each moves the target on the screen: to the right, and ahead (up the screen). */
static struct {
    SDL_Keycode sym;
    int8_t right, ahead;
} const ed_pan_keys[] = {
    { SDLK_UP, 0, 1 },
    { SDLK_DOWN, 0, -1 },
    { SDLK_LEFT, -1, 0 },
    { SDLK_RIGHT, 1, 0 },
};

static uint32_t ed_pan_held; /* a bit for each row of ed_pan_keys that is down */
static bool ed_pan_fast;     /* Shift was held at the last key event */

/* The arrows are the map's while it has the keyboard: not under a dialog, whose fields and lists take them, nor under
 * the Trigger Editor's or the Object Editor's window. */
static bool Ed_KeyPanCan(void) { return ed.doc.open && ed.dialog == DLG_NONE && !Ed_ScriptShown() && !edoe.open; }

/* A key went down or up. An arrow with Ctrl or Alt is some other command's; a release always counts, so no arrow stays
 * held when the map loses the keyboard between its press and its release. */
void Ed_KeyPanEvent(SDL_Event const *e) {
    if (e->type != SDL_KEYDOWN && e->type != SDL_KEYUP) return;
    uint16_t const mod = e->key.keysym.mod;
    bool const down = e->type == SDL_KEYDOWN && Ed_KeyPanCan() && !(mod & (KMOD_CTRL | KMOD_ALT));
    FOR_LOOP(i, sizeof(ed_pan_keys) / sizeof(*ed_pan_keys)) {
        if (ed_pan_keys[i].sym != e->key.keysym.sym) continue;
        ed_pan_held = down ? ed_pan_held | 1u << i : ed_pan_held & ~(1u << i);
    }
    ed_pan_fast = mod & KMOD_SHIFT;
}

/* A frame of msec milliseconds with the arrows as they are held: the target moves along the view's own right and ahead
 * on the ground and stays on the map. */
void Ed_KeyPanFrame(uint32_t msec) {
    int32_t right = 0, ahead = 0;
    float rect[4];
    if (!Ed_KeyPanCan()) ed_pan_held = 0;
    if (!ed_pan_held) return;
    FOR_LOOP(i, sizeof(ed_pan_keys) / sizeof(*ed_pan_keys)) {
        if (!(ed_pan_held & 1u << i)) continue;
        right += ed_pan_keys[i].right, ahead += ed_pan_keys[i].ahead;
    }
    /* the view looks along its rotation, 90 degrees less its yaw (ed_view.c's Ed_ViewCamera) */
    float const rot = (90 - ed.cam.angles.z) * (float)M_PI / 180;
    float const step = ed.cam.dist * ED_KEYPAN_SPEED * (ed_pan_fast ? ED_KEYPAN_FAST : 1) * msec / 1000;
    Ed_MapRect(rect);
    ed.cam.pos.x += (ahead * cosf(rot) + right * sinf(rot)) * step;
    ed.cam.pos.y += (ahead * sinf(rot) - right * cosf(rot)) * step;
    ed.cam.pos.x = MAX(rect[0], MIN(rect[2], ed.cam.pos.x)), ed.cam.pos.y = MAX(rect[1], MIN(rect[3], ed.cam.pos.y));
}
