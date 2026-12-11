/*
 * test_editor_tools.c - the toolbar's Selection Brush and module buttons and the pathing view's key
 * (games/warcraft-3/editor/ed_tools.c, docs/editor/toolbar.md) with test_editor.h's hand, in each edition, on the
 * pathing maps. Each fixture's [WorldEditArt] names its own icons; The Frozen Throne's has none for the Import
 * Manager.
 */
#include <math.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_script.h"

static struct {
    cstring_t expansion, map;
    char tag;
    bool import;
} const tl_editions[] = {
    { "0", TE_PATHING, 'R', true },
    { "1", TE_PATHING_TFT, 'X', false },
};

static uint32_t tl_ed;

static cstring_t TL_T(cstring_t text) {
    static char out[4][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tl_editions[tl_ed].tag, out[next++ % 4], ED_MAX_STRING);
}

/* A toolbar icon of the edition: its alpha (0 when it is not drawn) and where it is. */
static uint8_t TL_Icon(cstring_t name, float *x, float *y) { return TE_Icon(TL_T(name), x, y); }

/* Whether SelectedButtonOverlay lies over the button around a point. */
static bool TL_Marked(float x, float y) {
    FOR_LOOP(i, te.num_squares) {
        struct nk_rect const *r = &te.squares[i];
        struct nk_color const c = te.square_colors[i];
        if (c.r == ed.picked.r && c.g == ed.picked.g && c.b == ed.picked.b && c.a == ed.picked.a &&
            fabsf(r->x + r->w / 2 - x) <= TE_SLOP && fabsf(r->y + r->h / 2 - y) <= TE_SLOP)
            return true;
    }
    return false;
}

/* The buttons stand in [WorldEditArt]'s order between Redo and Test Map, each with its edition's icon; without a
 * brush the Selection Brush is the marked one, and with the map up the Terrain Editor. A brush taken up unmarks the
 * Selection Brush; a click on it puts the brush down and keeps the selection. The Trigger Editor's button shows the
 * script and takes the mark from the Terrain Editor's, whose click closes it again. P switches the pathing view, the
 * View menu names the key, Ctrl+P does not switch it. */
static void TL_Step(void) {
    static cstring_t const order[] = { "Editor-Toolbar-Redo.blp", "TestSelect-#", "TestModTerrain-#", "TestModScript-#",
                                       "TestModSound-#", "TestModObject-#", "Editor-TestMap.blp" };
    float x, y, at = 0;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !TL_Icon("TestSelect-#", &x, &y)) break;
        FOR_LOOP(i, sizeof(order) / sizeof(*order)) {
            T_ASSERT(TL_Icon(order[i], &x, &y) && x > at);
            at = x;
        }
        T_EQ(TL_Icon("TestModImport-#", &x, &y) != 0, tl_editions[tl_ed].import);
        T_ASSERT(TL_Icon("TestSelect-#", &x, &y) == 255 && TL_Marked(x, y));
        T_ASSERT(TL_Icon("TestModTerrain-#", &x, &y) == 255 && TL_Marked(x, y));
        T_ASSERT(TL_Icon("TestModScript-#", &x, &y) == 255 && !TL_Marked(x, y));
        ed.brush.tool = BRUSH_RAISE, ed.sel = (edPick_t){ LAYER_DOODADS, 0 };
        TL_Icon("TestSelect-#", &x, &y), TE_Move(x, y), te.stage++;
        break;
    case 1:
        if (!TE_Find(TL_T("Auswahlpinsel-#"))) break; /* its tooltip */
        T_ASSERT(TL_Icon("TestSelect-#", &x, &y) && !TL_Marked(x, y));
        TE_Down(x, y), te.release = true, te.stage++;
        break;
    case 2:
        if (ed.brush.tool != -1) break;
        T_ASSERT(ed.sel.layer == LAYER_DOODADS && ed.sel.index == 0);
        T_ASSERT(TL_Icon("TestModScript-#", &x, &y) && !Ed_ScriptShown());
        TE_Down(x, y), te.release = true, te.stage++;
        break;
    case 3:
        if (!Ed_ScriptShown() || !TE_Find(TL_T("Auslöser-Editor-#"))) break; /* the tooltip under the pointer */
        T_ASSERT(TL_Icon("TestModScript-#", &x, &y) && TL_Marked(x, y));
        T_ASSERT(TL_Icon("TestModTerrain-#", &x, &y) == 255 && !TL_Marked(x, y));
        TE_Down(x, y), te.release = true, te.stage++;
        break;
    case 4:
        if (Ed_ScriptShown() || !TE_Find(TL_T("Gelände-Editor-#"))) break;
        T_ASSERT(TL_Icon("TestModTerrain-#", &x, &y) && TL_Marked(x, y));
        T_ASSERT(!ed.layers[LAYER_PATHING]);
        TE_Key(SDLK_p, KMOD_LCTRL), te.stage++;
        break;
    case 5:
        T_ASSERT(!ed.layers[LAYER_PATHING]);
        TE_Key(SDLK_p, 0), te.stage++;
        break;
    case 6:
        T_ASSERT(ed.layers[LAYER_PATHING]);
        if (TE_Click(TL_T("Ansicht-#"))) te.stage++;
        break;
    case 7:
        if (!TE_Find("P")) break;
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 8:
        TE_Key(SDLK_p, 0), te.stage++;
        break;
    case 9:
        T_ASSERT(!ed.layers[LAYER_PATHING]);
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor, toolbar_has_the_selection_brush_and_the_modules) {
    FOR_LOOP(e, sizeof(tl_editions) / sizeof(*tl_editions)) {
        tl_ed = e;
        TE_Begin(TL_Step);
        Cvar_Set("fs_expansion", tl_editions[e].expansion);
        TE_Run(tl_editions[e].map);
        T_EQ(te.stage, 10u);
    }
    Cvar_Set("fs_expansion", "0");
}
