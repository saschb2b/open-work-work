/*
 * test_editor_paint.c - the Doodad palette's Paint mode (docs/editor/doodad-paint.md, games/warcraft-3/editor/
 * ed_paint.c). On the pathing maps of both editions, XFix chosen and Paint Mode switched on from the palette: a press
 * at -256, -256 strews up to Density posts inside Brush Size around it, each on dry ground and apart from every other
 * doodad; a move shorter than half the radius strews nothing, a longer one strews again; letting go makes the stroke
 * one edit under World Editor's WESTRING_UNDO_ADD_DOODAD, which one Undo takes back whole. A stroke over the pond
 * strews nothing and makes no edit, and with the mode off a click places one post as before.
 */
#include <math.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_doodad.h"
#include "games/warcraft-3/editor/ed_group.h"
#include "games/warcraft-3/editor/ed_paint.h"
#include "games/warcraft-3/editor/ed_scatter.h"

#define TP_DOODADS 5 // the pathing map's doodads
#define TP_SNAP 32.0f // world units; how far a placement may stand from the point it was strewn at (the grid)
#define TP_POST MAKEFOURCC('X', 'F', 'i', 'x') // the fixture's post, a doodad that stands on the ground

static struct {
    uint32_t done;     /* the history before the stroke */
    uint32_t first;    /* doodads after the stroke's first step */
} tp;

static dooDoodad_t const *TP_Doodad(uint32_t i) { return &((dooDoodad_t const *)Ed_List(LAYER_DOODADS)->recs)[i]; }
static uint32_t TP_Count(void) { return ARRAY_COUNT(Ed_List(LAYER_DOODADS)->recs); }

/* The window point over world x, y, for a press or a move there. */
static struct nk_vec2 TP_At(float x, float y) {
    struct nk_vec2 p = { 0, 0 };
    T_ASSERT(Ed_Project(x, y, 0, &p));
    return p;
}

/* Every doodad past the map's own: a post within reach of the stroke's steps, on dry ground of one level, and none
 * nearer another doodad than the spacing allows. */
static void TP_CheckStrewn(float reach) {
    for (uint32_t i = TP_DOODADS; i < TP_Count(); i++) {
        dooDoodad_t const *d = TP_Doodad(i);
        T_EQ(d->id, (uint32_t)TP_POST);
        T_ASSERT(hypotf(d->pos[0] + 256, d->pos[1] + 256) <= reach + TP_SNAP);
        T_ASSERT(Ed_ScatterGround(d->pos, false) == SC_COUNT);
        FOR_LOOP(j, i) T_ASSERT(hypotf(TP_Doodad(j)->pos[0] - d->pos[0], TP_Doodad(j)->pos[1] - d->pos[1]) >= ED_SCATTER_SPACING - TP_SNAP);
    }
}

static void TP_Step(void) {
    struct nk_vec2 p;
    edString_t name;
    if (!ed.doc.open) return;
    switch (te.stage) {
    case 0:
        T_EQ(TP_Count(), (uint32_t)TP_DOODADS);
        T_ASSERT(Ed_DoodadChoose(TP_POST));
        edd.rng = 12345, edpaint.size = 2, edpaint.density = 4;
        TE_Key(SDLK_d, 0), te.stage++; /* the Layer menu's Doodads: the palette window shows the Doodad palette */
        break;
    case 1:
        T_ASSERT(!edpaint.on && TE_Find("Density"));
        T_ASSERT(TE_Click("Paint Mode"));
        te.stage++;
        break;
    case 2: { /* on: no single placement's preview or ghost, the circle is the preview */
        dooDoodad_t d;
        T_ASSERT(edpaint.on);
        ed.over_map = true, ed.pointer = TP_At(-256, -256);
        T_ASSERT(!Ed_Placing(&d));
        tp.done = ed.doc.done;
        p = TP_At(-256, -256), TE_Down(p.x, p.y), te.stage++;
        break;
    }
    case 3: /* the first step: up to Density posts inside the brush */
        T_EQ(ed.drag, DRAG_PAINT);
        tp.first = TP_Count();
        T_ASSERT(tp.first > TP_DOODADS && tp.first <= TP_DOODADS + 4u);
        TP_CheckStrewn(256);
        p = TP_At(-256, -200), TE_Move(p.x, p.y), te.stage++;
        break;
    case 4: /* 56 world units: less than half the radius, no new step */
        T_EQ(TP_Count(), tp.first);
        p = TP_At(-256, -96), TE_Move(p.x, p.y), te.stage++;
        break;
    case 5: /* 160 more: a second step around -256, -96 */
        T_ASSERT(TP_Count() > tp.first);
        TP_CheckStrewn(256 + 160);
        TE_Up(), te.stage++;
        break;
    case 6: /* the stroke is one edit */
        T_EQ(ed.drag, DRAG_NONE);
        T_EQ(ed.doc.done, tp.done + 1);
        T_ASSERT(Ed_CanUndo() && Ed_GroupNamed(Ed_UndoCmd(), &name) && name == S_UNDO_ADD_DOODAD);
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 7: /* one Undo takes it all back; a stroke over the pond strews nothing and makes no edit */
        T_EQ(TP_Count(), (uint32_t)TP_DOODADS);
        T_EQ(ed.doc.done, tp.done);
        edpaint.size = 1;
        p = TP_At(384, 384), TE_Down(p.x, p.y), te.stage++;
        break;
    case 8:
        T_EQ(TP_Count(), (uint32_t)TP_DOODADS);
        TE_Up(), te.stage++;
        break;
    case 9:
        T_EQ(ed.doc.done, tp.done);
        T_ASSERT(TE_Click("Paint Mode"));
        te.stage++;
        break;
    case 10: { /* off: the preview is back, and a click places one post */
        dooDoodad_t d;
        T_ASSERT(!edpaint.on);
        ed.over_map = true, ed.pointer = TP_At(-160, -300);
        T_ASSERT(Ed_Placing(&d));
        p = TP_At(-160, -300), TE_Down(p.x, p.y), te.release = true, te.stage++;
        break;
    }
    case 11:
        T_EQ(TP_Count(), TP_DOODADS + 1u);
        T_EQ(ed.doc.done, tp.done + 1);
        TE_Key(SDLK_z, KMOD_LCTRL), te.stage++;
        break;
    case 12:
        T_EQ(ed.doc.done, 0u);
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_paint, a_held_stroke_strews_the_chosen_doodad_as_one_edit) {
    static struct { cstring_t expansion, map; } const editions[] = {
        { "0", TE_PATHING },
        { "1", TE_PATHING_TFT },
    };
    FOR_LOOP(e, sizeof(editions) / sizeof(*editions)) {
        memset(&tp, 0, sizeof(tp));
        edpaint.on = nk_false;
        TE_Begin(TP_Step);
        Cvar_Set("fs_expansion", editions[e].expansion);
        TE_Run(editions[e].map);
        T_EQ(te.stage, 13u);
    }
    edpaint = (edPaint_t){ .size = 2, .density = 3 };
    Cvar_Set("fs_expansion", "0");
}
