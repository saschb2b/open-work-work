/*
 * test_editor_clipturn.c - World Editor's Mirror Paste and Rotate Paste (games/warcraft-3/editor/ed_clip.c,
 * docs/editor/clipboard.md) from the Edit menu, by mouse, on the pathing map of each edition: the clipboard turned
 * or mirrored about its main object, its units' facings with it but a building's, and each further item adding to
 * the last. The fixture strings tag the menu items with the edition's letter (WESTRING_MENU_PASTE_FLIPH, _ROTCW).
 */
#include <math.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_clip.h"
#include "games/warcraft-3/editor/ed_select.h"
#include "games/warcraft-3/editor/ed_unit.h"
#include "games/warcraft-3/editor/ed_view.h"

#define CT_NEAR 0.5f    // world units; how far a pasted offset may be from the one worked out (float sums)
#define CT_TURN 0.001f  // radians; how far a facing may differ from the one worked out

static struct { cstring_t expansion, map; char tag; } const ct_editions[] = {
    { "0", TE_PATHING, 'R' },
    { "1", TE_PATHING_TFT, 'X' },
};

/* The objects the test copies, the footman at -256, -256 the main one; where each stands once placed (a building
 * snaps to the pathing cells) and its facing. */
static struct {
    cstring_t id;
    float at[2], facing;
} const ct_objs[] = {
    { "hXbl", { -384, -128 }, -1 },
    { "hXft", { -128, -192 }, 1.0f },
    { "hXft", { -256, -256 }, 0.5f },
};
#define CT_OBJS (sizeof(ct_objs) / sizeof(*ct_objs))

static struct {
    uint32_t ed, base;      /* the edition; the units before a paste */
    float pos[CT_OBJS][2];  /* where the copied objects stand */
    float angle[CT_OBJS];
} ct;

static float CT_Turn(float a, float b) { return fabsf(remainderf(a - b, 2 * (float)M_PI)); }
static dooUnit_t const *CT_Unit(uint32_t i) { return &((dooUnit_t const *)Ed_List(LAYER_UNITS)->recs)[i]; }

static bool CT_Click(cstring_t text) {
    char tagged[ED_MAX_STRING];
    return TE_Click(TE_Tagged(text, ct_editions[ct.ed].tag, tagged, sizeof(tagged)));
}

/* A press on the map at world point x, y, which a paste puts the main object at. */
static void CT_Press(float x, float y) {
    struct nk_vec2 p = { 0, 0 };
    T_ASSERT(Ed_Project(x, y, ed.re->GetHeightAtPoint(x, y), &p));
    ct.base = ARRAY_COUNT(Ed_List(LAYER_UNITS)->recs);
    TE_Down(p.x, p.y), te.release = true;
}

/* The paste just put down: each copy where the transform (dx, dy) -> (m0 dx + m1 dy, m2 dx + m3 dy) takes its
 * object's offset from the main one, the footmen facing turn + sign * their facing, the building as it faced. */
static void CT_Check(int8_t const m[4], float turn, float sign) {
    dooUnit_t const *main = CT_Unit(ct.base + CT_OBJS - 1);
    T_EQ(ARRAY_COUNT(Ed_List(LAYER_UNITS)->recs), ct.base + CT_OBJS);
    FOR_LOOP(i, CT_OBJS) {
        dooUnit_t const *u = CT_Unit(ct.base + (uint32_t)i); /* pasted in the list's order, as copied */
        float const dx = ct.pos[i][0] - ct.pos[CT_OBJS - 1][0], dy = ct.pos[i][1] - ct.pos[CT_OBJS - 1][1];
        T_EQ(u->id, FS_SLKKey(ct_objs[i].id));
        T_ASSERT(fabsf(u->pos[0] - main->pos[0] - (m[0] * dx + m[1] * dy)) <= CT_NEAR);
        T_ASSERT(fabsf(u->pos[1] - main->pos[1] - (m[2] * dx + m[3] * dy)) <= CT_NEAR);
        T_ASSERT(CT_Turn(u->angle, ct_objs[i].facing < 0 ? ct.angle[i] : turn + sign * ct.angle[i]) <= CT_TURN);
    }
}

static void CT_Step(void) {
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        Ed_SelNone();
        FOR_LOOP(i, CT_OBJS) {
            uint32_t const n = ARRAY_COUNT(Ed_List(LAYER_UNITS)->recs);
            T_ASSERT(Ed_UnitChoose(FS_SLKKey(ct_objs[i].id), 0));
            T_ASSERT(Ed_UnitPlaceTurned(ct_objs[i].at[0], ct_objs[i].at[1], ct_objs[i].facing < 0 ? NULL : &ct_objs[i].facing));
            memcpy(ct.pos[i], CT_Unit(n)->pos, sizeof(ct.pos[i])), ct.angle[i] = CT_Unit(n)->angle;
        }
        edu.object = -1;
        Ed_SelNone();
        FOR_LOOP(i, CT_OBJS) Ed_SelAdd((edPick_t){ LAYER_UNITS, (int32_t)(ct.base = ARRAY_COUNT(Ed_List(LAYER_UNITS)->recs)) - (int32_t)CT_OBJS + (int32_t)i });
        Ed_CmdCopy();
        T_EQ(Ed_ClipCount(), (uint32_t)CT_OBJS);
        te.stage++;
        break;
    case 1: if (CT_Click("Bearbeiten-#")) te.stage++; break;
    case 2: if (CT_Click("Um 90 Grad rechts gedreht einfügen-#")) te.stage++; break;
    case 3:
        T_ASSERT(Ed_ClipPasting()); /* the item starts the paste */
        CT_Press(200, 200), te.stage++;
        break;
    case 4: /* 90 degrees clockwise: (dx, dy) -> (dy, -dx), a facing a quarter turn less */
        if (ARRAY_COUNT(Ed_List(LAYER_UNITS)->recs) == ct.base) break;
        CT_Check((int8_t[]){ 0, 1, -1, 0 }, -(float)M_PI / 2, 1);
        te.stage++;
        break;
    case 5: if (CT_Click("Bearbeiten-#")) te.stage++; break;
    case 6: if (CT_Click("Waagerecht gespiegelt einfügen-#")) te.stage++; break;
    case 7:
        T_ASSERT(Ed_ClipPasting());
        CT_Press(-200, 200), te.stage++;
        break;
    case 8: /* then mirrored left | right: (dx, dy) -> (-dy, -dx), a facing 3 pi / 2 - a */
        if (ARRAY_COUNT(Ed_List(LAYER_UNITS)->recs) == ct.base) break;
        CT_Check((int8_t[]){ 0, -1, -1, 0 }, 3 * (float)M_PI / 2, -1);
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 9: /* the map back as it opened, so it closes unchanged */
        T_ASSERT(!Ed_ClipPasting());
        while (ed.doc.done) Ed_Undo();
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_clipturn, mirror_and_rotate_paste_turn_the_clipboard_about_its_main_object) {
    FOR_LOOP(e, sizeof(ct_editions) / sizeof(*ct_editions)) {
        memset(&ct, 0, sizeof(ct));
        ct.ed = e;
        TE_Begin(CT_Step);
        Cvar_Set("fs_expansion", ct_editions[e].expansion);
        TE_Run(ct_editions[e].map);
        T_EQ(te.stage, 10u);
    }
    Cvar_Set("fs_expansion", "0");
}
