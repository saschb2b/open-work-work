/*
 * test_editor_select.c - the selection as the viewport shows it (docs/editor/selection.md,
 * games/warcraft-3/editor/ed_select.c): a selected doodad or unit that is drawn as its model gets a white box over the
 * map, which a tree's crown cannot hide as it hides the selection circle on the ground. By mouse through the host's
 * real loop, on the pathing maps of both editions, whose placements have models in the stand-in renderer.
 */
#include <math.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_select.h"

#define TS_STAGES 5 // the stage the box test's last step leaves
#define TS_DOODAD 2 // the pathing maps' XBar at -320 -320, clear of the units and of the palette window

/* The white square outline of the last frame around record index of a layer: centred on its position's column of
 * pixels and holding the point it stands on in its lower half, as a box that stands on that point does. Its side in
 * pixels; 0 when there is none. */
static float TS_Box(edLayer_t layer, uint32_t index) {
    float const *pos = Ed_Pos(layer, index);
    struct nk_vec2 p;
    if (!Ed_Project(pos[0], pos[1], pos[2], &p)) return 0;
    FOR_LOOP(i, te.num_outlines) {
        struct nk_rect const *r = &te.outlines[i];
        bool const column = fabsf(r->x + r->w / 2 - p.x) <= TE_SLOP;
        if (column && p.y >= r->y + r->h / 2 - TE_SLOP && p.y <= r->y + r->h) return r->w;
    }
    return 0;
}

/* A click on a doodad's model selects it and draws its box, a click on a unit moves the box there, Escape takes it
 * away. */
static void TS_StepBox(void) {
    struct nk_vec2 p;
    float const *pos = !ed.doc.open ? NULL : te.stage < 2 ? Ed_Pos(LAYER_DOODADS, TS_DOODAD) : Ed_Pos(LAYER_UNITS, 0);
    if (!pos || !Ed_Project(pos[0], pos[1], pos[2], &p)) return;
    switch (te.stage) {
    case 0:
        T_ASSERT(TE_Entity(LAYER_DOODADS, TS_DOODAD) && TE_Entity(LAYER_UNITS, 0)); /* both drawn as models */
        T_ASSERT(TS_Box(LAYER_DOODADS, TS_DOODAD) == 0 && TS_Box(LAYER_UNITS, 0) == 0);
        TE_Down(p.x, p.y), te.release = true, te.stage++;
        break;
    case 1:
        T_ASSERT(ed.sel.layer == LAYER_DOODADS && ed.sel.index == TS_DOODAD);
        T_ASSERT(TE_Selected(LAYER_DOODADS, TS_DOODAD)); /* the circle on the ground stays */
        T_ASSERT(TS_Box(LAYER_DOODADS, TS_DOODAD) >= 2 * ED_SEL_MIN);
        T_ASSERT(TS_Box(LAYER_UNITS, 0) == 0);
        te.stage++;
        break;
    case 2: TE_Down(p.x, p.y), te.release = true, te.stage++; break;
    case 3:
        T_ASSERT(ed.sel.layer == LAYER_UNITS && ed.sel.index == 0);
        T_ASSERT(TS_Box(LAYER_UNITS, 0) >= 2 * ED_SEL_MIN);
        T_ASSERT(TS_Box(LAYER_DOODADS, TS_DOODAD) == 0);
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 4:
        T_ASSERT(TS_Box(LAYER_UNITS, 0) == 0);
        T_EQ(ed.doc.count, 0u); /* selecting is no edit */
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor_select, a_selected_object_shows_a_box_over_the_map) {
    static struct { cstring_t expansion, map; } const editions[] = { { "0", TE_PATHING }, { "1", TE_PATHING_TFT } };
    FOR_LOOP(e, sizeof(editions) / sizeof(*editions)) {
        TE_Begin(TS_StepBox);
        Cvar_Set("fs_expansion", editions[e].expansion);
        TE_Run(editions[e].map);
        T_EQ(te.stage, (uint32_t)TS_STAGES);
    }
    Cvar_Set("fs_expansion", "0");
}
