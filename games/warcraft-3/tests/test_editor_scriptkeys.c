/*
 * test_editor_scriptkeys.c - the keys that close the script window (games/warcraft-3/editor/ed_script.c,
 * docs/editor/script.md) with test_editor.h's hand, in each edition, on the pathing maps: Escape closes the window,
 * with the caret in its text or not, and F4 closes the window it opened; neither changes the map. A doodad selected
 * before stays selected: the Escape that closes the window is the window's alone.
 */
#include <string.h>

#include "test_editor.h"

#define TK_TEXT_X 200 // pixels; a point inside the script window's text: right of the gutter
#define TK_TEXT_Y 160 // pixels; below the toolbar, the title and the label

static struct {
    cstring_t expansion, map;
} const tk_editions[] = {
    { "0", TE_PATHING },
    { "1", TE_PATHING_TFT },
};

/* A doodad is selected, then F4 shows the window. Escape closes it (it stayed: only Close Module and the close box
 * shut it) and the doodad is still selected. F4 again, a click puts the caret in the text, Escape closes it. F4, then
 * F4 closes it (it stayed open); F4, a click in the text, F4 closes it too: a function key is no text. */
static void TK_Step(void) {
    struct nk_vec2 p;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !Ed_Project(Ed_Pos(LAYER_DOODADS, 0)[0], Ed_Pos(LAYER_DOODADS, 0)[1], 0, &p)) break;
        TE_Down(p.x, p.y), TE_Up(), te.stage++;
        break;
    case 1:
        T_ASSERT(ed.sel.layer == LAYER_DOODADS && ed.sel.index == 0);
        TE_Key(SDLK_F4, 0), te.stage++;
        break;
    case 2: if (Ed_ScriptShown() && TE_Find("1")) TE_Key(SDLK_ESCAPE, 0), te.stage++; break;
    case 3:
        T_ASSERT(!Ed_ScriptShown());
        T_EQ(ed.sel.index, 0); /* the window took the key */
        TE_Key(SDLK_F4, 0), te.stage++;
        break;
    case 4: if (Ed_ScriptShown() && TE_Find("1")) TE_Down(TK_TEXT_X, TK_TEXT_Y), te.release = true, te.stage++; break;
    case 5: if (Ed_ScriptTyping()) TE_Key(SDLK_ESCAPE, 0), te.stage++; break;
    case 6:
        T_ASSERT(!Ed_ScriptShown() && !Ed_ScriptTyping());
        TE_Key(SDLK_F4, 0), te.stage++;
        break;
    case 7: if (Ed_ScriptShown() && TE_Find("1")) TE_Key(SDLK_F4, 0), te.stage++; break;
    case 8:
        T_ASSERT(!Ed_ScriptShown());
        TE_Key(SDLK_F4, 0), te.stage++;
        break;
    case 9: if (Ed_ScriptShown() && TE_Find("1")) TE_Down(TK_TEXT_X, TK_TEXT_Y), te.release = true, te.stage++; break;
    case 10: if (Ed_ScriptTyping()) TE_Key(SDLK_F4, 0), te.stage++; break;
    case 11:
        T_ASSERT(!Ed_ScriptShown() && !ed.doc.count && !Ed_Dirty());
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor, escape_and_f4_close_the_script_window) {
    FOR_LOOP(e, sizeof(tk_editions) / sizeof(*tk_editions)) {
        TE_Begin(TK_Step);
        Cvar_Set("fs_expansion", tk_editions[e].expansion);
        TE_Run(tk_editions[e].map);
        T_EQ(te.stage, 12u);
    }
    Cvar_Set("fs_expansion", "0");
}
