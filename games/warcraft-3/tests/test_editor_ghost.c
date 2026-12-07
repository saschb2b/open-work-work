/*
 * test_editor_ghost.c - the placement ghost (docs/editor/placement-ghost.md, games/warcraft-3/editor/ed_ghost.c):
 * where the pathing refuses the chosen object its preview model is red, its footprint lies on the ground, and a click
 * places nothing unless Shift is held. On the pathing maps of both editions (tools/wc3fixturegen.py): doodad 0 XTst
 * stamps a wall of 4 by 4 cells, which a move makes war3map.wpm hold; the other cells are TE_UNSET, open to all. Of
 * the Unit palette hXft walks, hXsp flies (UnitData.slk's movetp, the fixture's only one) and hXbl is a building with
 * a pathing texture of 2 by 6 cells; of the Doodad palette XTst has the wall's texture, XNon none and XBrg a
 * bridge's, which clears. Doodad 2 XBar is a destructable with the bridge's texture as a wall, which war3map.wpm
 * never holds.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_doodad.h"
#include "games/warcraft-3/editor/ed_unit.h"

#define TG_STAGES 15 // the stage the step leaves

static struct {
    cstring_t expansion, map, saved;
} const tg_editions[] = {
    { "0", TE_PATHING, "Maps\\Scripted\\Ghost.w3m" },
    { "1", TE_PATHING_TFT, "Maps\\Scripted\\Ghost.w3x" },
};

/* Where the test moves the wall to (it covers 0..128 by -128..0), a point on it and one on open ground. */
static float const tg_wall[2] = { 64, -64 }, tg_on[2] = { 80, -48 }, tg_off[2] = { -208, -208 };
static float const tg_crate[2] = { -336, -336 }; /* on doodad 2 XBar, a destructable at -320 -320 with 4 by 4 cells */

static struct {
    uint32_t edition, fills, units, doodads;
} tg;

static uint32_t TG_Count(edLayer_t layer) { return ARRAY_COUNT(Ed_List(layer)->recs); }

/* Choose an object of the Unit palette (owner: the first player) or the Doodad palette, as a click in it does. */
static bool TG_Choose(edLayer_t layer, cstring_t id) {
    edd.object = edu.object = -1, edu.owner = 0;
    FOR_EACH_ARRAY(edUnitObj_t, o, edu.objects)
        if (layer == LAYER_UNITS && o->b.value == FS_SLKKey(id)) edu.object = (int32_t)(o - edu.objects);
    FOR_EACH_ARRAY(edObject_t, o, edd.objects)
        if (layer == LAYER_DOODADS && o->row->id == FS_SLKKey(id)) edd.object = (int32_t)(o - edd.objects);
    te.wait = 1;
    return edd.object >= 0 || edu.object >= 0;
}

static void TG_Point(float const at[2]) {
    struct nk_vec2 p;
    T_ASSERT(Ed_Project(at[0], at[1], 0, &p));
    TE_Move(p.x, p.y);
}

/* The preview model, the last entity drawn, is red and cells footprint cells lie on the ground; or it is untinted and
 * none do. */
static void TG_Ghost(uint32_t cells) {
    renderEntity_t const *e = te.num_ents ? &te.ents[te.num_ents - 1] : NULL;
    T_ASSERT(e != NULL);
    T_EQ(te.fills - tg.fills, cells);
    if (!e) return;
    T_EQ(e->tint_valid && e->tint.r > 2 * e->tint.g && e->tint.r > 2 * e->tint.b, cells > 0);
    T_EQ(e->number, 0u); /* the preview: nothing picks it */
}

/* A footman over the wall is red on one red cell: a click places nothing, a Shift-click places it. A flyer goes
 * there. A building over the wall is red on its 2 by 6 cells, and on open ground it is placed. The wall's own doodad
 * goes on open ground but not on the wall, where its 4 by 4 cells show; a doodad without pathing and a bridge go
 * anywhere. A footman on the placed barrel is refused by the barrel's own pathing texture. */
static void TG_Step(void) {
    switch (te.stage) {
    case 0:
        if (!ed.doc.open) break;
        tg.fills = te.fills, tg.units = TG_Count(LAYER_UNITS), tg.doodads = TG_Count(LAYER_DOODADS);
        Ed_Move(LAYER_DOODADS, 0, Ed_Pos(LAYER_DOODADS, 0), tg_wall);
        T_ASSERT(ed.doc.wpm->cells[(size_t)(ed.doc.wpm->height / 2 - 2) * ed.doc.wpm->width + ed.doc.wpm->width / 2 + 2] & WC3_PATH_UNWALKABLE);
        T_ASSERT(TG_Choose(LAYER_UNITS, "hXft"));
        TG_Point(tg_on), te.stage++;
        break;
    case 1:
        TG_Ghost(1);
        TE_Down(te.mx, te.my), te.release = true, te.stage++;
        break;
    case 2:
        T_EQ(TG_Count(LAYER_UNITS), tg.units); /* refused */
        SDL_SetModState(KMOD_LSHIFT);
        TE_Down(te.mx, te.my), te.release = true, te.stage++;
        break;
    case 3:
        SDL_SetModState(KMOD_NONE);
        T_EQ(TG_Count(LAYER_UNITS), tg.units + 1); /* Shift places it all the same */
        T_ASSERT(TG_Choose(LAYER_UNITS, "hXsp"));
        te.stage++;
        break;
    case 4:
        TG_Ghost(0); /* it flies: the wall does not close the air */
        T_ASSERT(TG_Choose(LAYER_UNITS, "hXbl"));
        te.stage++;
        break;
    case 5:
        TG_Ghost(12);
        TE_Down(te.mx, te.my), te.release = true, te.stage++;
        break;
    case 6:
        T_EQ(TG_Count(LAYER_UNITS), tg.units + 1);
        TG_Point(tg_off), te.stage++;
        break;
    case 7:
        TG_Ghost(0);
        TE_Down(te.mx, te.my), te.release = true, te.stage++;
        break;
    case 8:
        T_EQ(TG_Count(LAYER_UNITS), tg.units + 2);
        T_ASSERT(TG_Choose(LAYER_DOODADS, "XTst"));
        te.stage++;
        break;
    case 9:
        TG_Ghost(0);
        TG_Point(tg_on), te.stage++;
        break;
    case 10:
        TG_Ghost(16);
        TE_Down(te.mx, te.my), te.release = true, te.stage++;
        break;
    case 11:
        T_EQ(TG_Count(LAYER_DOODADS), tg.doodads);
        T_ASSERT(TG_Choose(LAYER_DOODADS, "XNon"));
        te.stage++;
        break;
    case 12:
        TG_Ghost(0);
        T_ASSERT(TG_Choose(LAYER_DOODADS, "XBrg"));
        te.stage++;
        break;
    case 13:
        TG_Ghost(0);
        T_ASSERT(TG_Choose(LAYER_UNITS, "hXft"));
        TG_Point(tg_crate), te.stage++;
        break;
    case 14: /* the barrel is a destructable: war3map.wpm has no cell of it, its pathing texture refuses all the same */
        T_EQ(ed.doc.wpm->cells[(size_t)(ed.doc.wpm->height / 2 - 11) * ed.doc.wpm->width + ed.doc.wpm->width / 2 - 11], TE_UNSET);
        TG_Ghost(1);
        edu.object = -1;
        TE_RemoveSaved(tg_editions[tg.edition].saved);
        T_ASSERT(Ed_SaveAs(tg_editions[tg.edition].saved));
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++; /* saved: it quits without a question */
        break;
    }
}

TEST(editor, the_placement_ghost_is_red_where_the_pathing_refuses_it) {
    FOR_LOOP(e, sizeof(tg_editions) / sizeof(*tg_editions)) {
        tg.edition = e;
        TE_Begin(TG_Step);
        Cvar_Set("fs_expansion", tg_editions[e].expansion);
        TE_Run(tg_editions[e].map);
        T_EQ(te.stage, (uint32_t)TG_STAGES);
    }
    Cvar_Set("fs_expansion", "0");
}
