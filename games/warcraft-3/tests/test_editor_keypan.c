/*
 * test_editor_keypan.c - panning the viewport with the arrow keys (games/warcraft-3/editor/ed_keypan.c,
 * docs/editor/viewport-keys.md) with test_editor.h's hand, in each edition: a held arrow moves the camera's target
 * every frame without a repeated key event and its release stops it, the speed follows the zoom and Shift, the
 * direction follows the view's turn, the target stays on the map, and a dialog, an arrow with Ctrl and a map that is
 * closed take nothing. The pathing maps Maps\Editor\Pathing.w3m and .w3x reach from -512 to 512.
 */
#include <math.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_keypan.h"
#include "games/warcraft-3/editor/ed_newmap.h"
#include "games/warcraft-3/editor/ed_region.h"

#define TK_SLOP 0.01f // world units; float error of a step

static struct {
    cstring_t expansion, map;
} const tk_editions[] = {
    { "0", TE_PATHING },
    { "1", TE_PATHING_TFT },
};

static vec2_t tk_at; /* the camera's target a stage ago */
static float tk_fast; /* how far a frame went with Shift held */

/* An arrow, or any key, down or up as SDL sends it, with the modifiers held. */
static void TK_Key(SDL_Keycode sym, bool down, uint16_t mod) {
    SDL_PushEvent(&(SDL_Event){ .key = { .type = down ? SDL_KEYDOWN : SDL_KEYUP, .state = down ? SDL_PRESSED : SDL_RELEASED, .keysym = { .sym = sym, .mod = mod } } });
    te.wait = 1;
}

/* How far a frame of msec moves the target from the map's middle with the arrows as they are held. */
static vec2_t TK_Frame(uint32_t msec) {
    ed.cam.pos = (vec2_t){ 0, 0 };
    Ed_KeyPanFrame(msec);
    return ed.cam.pos;
}

/* Up is held over frames and let go; Right alone by fixed frames: twice as far twice as far out, farther with Shift,
 * ahead of a view turned to the east; the map's edge holds the target; then what takes no arrow. */
static void TK_Step(void) {
    static w3cCamera_t const east = { .rotation = 0, .aoa = 304, .distance = 1000, .fov = 70 };
    vec2_t a, b;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !te.renders) break;
        tk_at = ed.cam.pos = (vec2_t){ 0, -400 };
        TK_Key(SDLK_UP, true, 0), te.stage++;
        break;
    case 1:
        T_ASSERT(ed.cam.pos.y > tk_at.y + 1 && fabsf(ed.cam.pos.x - tk_at.x) <= TK_SLOP);
        tk_at = ed.cam.pos, te.wait = 1, te.stage++; /* no event: the key is held */
        break;
    case 2:
        T_ASSERT(ed.cam.pos.y > tk_at.y + 1 && fabsf(ed.cam.pos.x - tk_at.x) <= TK_SLOP);
        TK_Key(SDLK_UP, false, 0), te.stage++;
        break;
    case 3: tk_at = ed.cam.pos, te.wait = 1, te.stage++; break;
    case 4:
        T_ASSERT(ed.cam.pos.x == tk_at.x && ed.cam.pos.y == tk_at.y);
        TK_Key(SDLK_RIGHT, true, 0), te.stage++;
        break;
    case 5:
        ed.cam.dist = 1000, a = TK_Frame(100);
        ed.cam.dist = 2000, b = TK_Frame(100);
        T_ASSERT(a.x > 0 && fabsf(a.y) <= TK_SLOP && fabsf(b.x - 2 * a.x) <= TK_SLOP);
        b = TK_Frame(200);
        T_ASSERT(fabsf(b.x - 4 * a.x) <= TK_SLOP);
        Ed_SetView(&east), b = TK_Frame(100); /* the view looks east: right on the screen is south */
        T_ASSERT(fabsf(b.x) <= TK_SLOP && fabsf(b.y + a.x) <= TK_SLOP);
        b = TK_Frame(100000);
        T_ASSERT(b.x == 0 && b.y == -512);
        TK_Key(SDLK_UP, true, KMOD_LSHIFT), te.stage++; /* Right is still down: ahead and to the right, fast */
        break;
    case 6:
        ed.cam.dist = 1000, a = TK_Frame(100), tk_fast = a.x;
        T_ASSERT(a.x > 0 && fabsf(a.x + a.y) <= TK_SLOP);
        TK_Key(SDLK_LSHIFT, false, 0), te.stage++;
        break;
    case 7:
        tk_at = TK_Frame(100);
        T_ASSERT(tk_at.x > 0 && tk_fast > tk_at.x * 1.5f);
        TK_Key(SDLK_UP, false, 0), TK_Key(SDLK_RIGHT, false, 0), te.stage++;
        break;
    case 8:
        T_ASSERT(TK_Frame(100).x == 0 && ed.cam.pos.y == 0);
        TK_Key(SDLK_LEFT, true, KMOD_LCTRL), te.stage++; /* Ctrl+Left is not the map's */
        break;
    case 9:
        T_ASSERT(TK_Frame(100).x == 0);
        TK_Key(SDLK_LEFT, false, 0), TK_Key(SDLK_DOWN, true, 0), te.stage++;
        break;
    case 10:
        T_ASSERT(TK_Frame(100).x < 0); /* down the screen, the view still looking east */
        Ed_CmdNewMap(), te.wait = 1, te.stage++;   /* a dialog comes up with Down held: it lets go */
        break;
    case 11:
        T_EQ(ed.dialog, DLG_NEWMAP);
        T_ASSERT(TK_Frame(100).x == 0 && ed.cam.pos.y == 0);
        TK_Key(SDLK_DOWN, true, 0), te.stage++; /* a list's key, not the map's */
        break;
    case 12:
        T_ASSERT(TK_Frame(100).x == 0 && ed.cam.pos.y == 0);
        TK_Key(SDLK_DOWN, false, 0), TK_Key(SDLK_ESCAPE, true, 0), te.stage++;
        break;
    case 13:
        if (ed.dialog != DLG_NONE) break;
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor, arrow_keys_pan_the_view) {
    FOR_LOOP(e, sizeof(tk_editions) / sizeof(*tk_editions)) {
        TE_Begin(TK_Step);
        Cvar_Set("fs_expansion", tk_editions[e].expansion);
        TE_Run(tk_editions[e].map);
        T_EQ(te.stage, 14u);
    }
    Cvar_Set("fs_expansion", "0");
}
