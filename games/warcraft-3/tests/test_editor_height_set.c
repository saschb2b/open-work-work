/*
 * test_editor_height_set.c - a doodad's height in a dragged set (docs/editor/doodad-height.md,
 * games/warcraft-3/editor/ed_select.c): every doodad of a selection dragged together stands on the ground under it
 * while it moves and after, a raised one as high over it as it was, and the one Undo of the drag takes every z back.
 * On the pathing maps of both editions (tools/wc3fixturegen.py): doodad 4 XNon at -320 128 and doodad 2 XBar at
 * -320 -320 on flat ground at 0, the slope beside the raised vertex at -256 256.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/common/w3_placing.h"
#include "games/warcraft-3/editor/ed_select.h"

#define THS_FLOAT 4    // war3map.doo index of XNon
#define THS_CRATE 2    // war3map.doo index of XBar
#define THS_STEP 8.0f  // world units; ed_height.c's step
#define THS_STAGES 8  // the stage the step leaves

static struct {
    cstring_t expansion, map;
} const ths_editions[] = {
    { "0", TE_PATHING },
    { "1", TE_PATHING_TFT },
};

static float const ths_slope[2] = { -288, 224 }; /* up the slope beside the raised vertex */

static struct {
    float was[2][3]; /* XNon and XBar when the drag began */
    uint32_t count;
} ths;

static float const *THS_Pos(uint32_t i) { return Ed_Pos(LAYER_DOODADS, i); }
static float THS_Ground(float const *pos) { return W3_GroundZ(ed.doc.w3e, NULL, pos); }

/* XNon is raised a step, then dragged up the slope with XBar in the set: both are on the ground under them while
 * they move, XNon a step over it; letting go is one edit that leaves them so, and its Undo puts both back. */
static void THS_Step(void) {
    float const *f = ed.doc.open ? THS_Pos(THS_FLOAT) : NULL, *c = ed.doc.open ? THS_Pos(THS_CRATE) : NULL;
    struct nk_vec2 p;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        ed.sel = (edPick_t){ LAYER_DOODADS, THS_FLOAT };
        SDL_PushEvent(&(SDL_Event){ .key = { .type = SDL_KEYDOWN, .state = SDL_PRESSED, .keysym = { .sym = SDLK_PAGEUP, .mod = KMOD_LCTRL } } });
        te.wait = 1, te.stage++;
        break;
    case 1:
        T_EQ(f[2], THS_STEP);
        Ed_SelAdd((edPick_t){ LAYER_DOODADS, THS_CRATE }), Ed_SelAdd((edPick_t){ LAYER_DOODADS, THS_FLOAT });
        T_EQ(Ed_SelCount(), 2u);
        memcpy(ths.was[0], f, sizeof(ths.was[0])), memcpy(ths.was[1], c, sizeof(ths.was[1]));
        ths.count = ed.doc.count;
        if (!Ed_Project(f[0], f[1], f[2], &p)) break;
        TE_Down(p.x, p.y), te.stage++;
        break;
    case 2:
        T_EQ(ed.drag, DRAG_MOVE);
        T_ASSERT(ed.sel.index == THS_FLOAT && Ed_SelCount() == 2);
        if (!Ed_Project(ths_slope[0], ths_slope[1], THS_Ground(ths_slope), &p)) break;
        TE_Move(p.x, p.y), te.stage++;
        break;
    case 3: /* while they are dragged: on the ground under them, the raised one its step over it */
        T_ASSERT(f[0] != ths.was[0][0] && THS_Ground(f) > 0);
        T_EQ(f[2], THS_Ground(f) + THS_STEP);
        T_ASSERT(c[0] - ths.was[1][0] == f[0] - ths.was[0][0] && c[1] - ths.was[1][1] == f[1] - ths.was[0][1]);
        T_EQ(c[2], THS_Ground(c));
        TE_Up(), te.stage++;
        break;
    case 4: /* one edit for the set, which leaves every z as the drag showed it */
        T_EQ(ed.doc.count, ths.count + 1);
        T_EQ(f[2], THS_Ground(f) + THS_STEP);
        T_EQ(c[2], THS_Ground(c));
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 5:
        T_ASSERT(!memcmp(f, ths.was[0], sizeof(ths.was[0])) && !memcmp(c, ths.was[1], sizeof(ths.was[1])));
        TE_Key(SDLK_y, KMOD_LCTRL), te.stage++;
        break;
    case 6:
        T_EQ(f[2], THS_Ground(f) + THS_STEP);
        T_EQ(c[2], THS_Ground(c));
        TE_Key(SDLK_z, KMOD_LCTRL), TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 7:
        if (ed.doc.done) break;
        T_EQ(f[2], 0.0f);                       /* as the map opened it: it quits without a question */
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, a_dragged_set_keeps_every_doodads_height) {
    FOR_LOOP(e, sizeof(ths_editions) / sizeof(*ths_editions)) {
        TE_Begin(THS_Step);
        Cvar_Set("fs_expansion", ths_editions[e].expansion);
        TE_Run(ths_editions[e].map);
        T_EQ(te.stage, (uint32_t)THS_STAGES);
    }
    Cvar_Set("fs_expansion", "0");
}
