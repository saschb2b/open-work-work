/*
 * test_editor_object_tree.c - the Object Editor's tree rows (games/warcraft-3/editor/ed_object_ui.c's Ed_ObjTreeRow,
 * docs/editor/object-filter.md) with test_editor.h's hand on the pathing maps, in both editions: a node's open or
 * closed mark stands before its text, not over its first letter, at every depth.
 */
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_object.h"

static struct {
    cstring_t expansion;
    char tag;
    cstring_t map;
} const tt_editions[] = {
    { "0", 'R', TE_PATHING },
    { "1", 'X', TE_PATHING_TFT },
};

static uint32_t tt_ed, tt_click; /* the edition of the running test; the next click of its walk */

static cstring_t TT_T(cstring_t text) {
    static char out[8][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tt_editions[tt_ed].tag, out[next++ % 8], ED_MAX_STRING);
}

static cstring_t const tt_walk[] = { "Modul-#", "Objekt-Editor-#", "Standard-Einheiten-#", "Mensch-#", "Nahkampf-#",
                                     NULL };

/* The rightmost x of the filled triangles whose centre is on a text's row (a mark's centroid is a third of its width
 * from its left for a right-pointing one, its middle for a down-pointing one: the text must start past its whole
 * extent, which is at most the row's height); -1 when no triangle is on the row. */
static float TT_MarkEnd(teText_t const *t) {
    float mark = -1; /* not "end": FOR_LOOP declares its own */
    FOR_LOOP(i, te.num_tris) {
        struct nk_vec2 const c = te.tris[i];
        if (c.y < t->rect.y || c.y > t->rect.y + t->rect.h || c.x > t->rect.x + t->rect.w) continue;
        mark = MAX(mark, c.x);
    }
    return mark;
}

/* Each node of the walk, open, has its mark on its row, and its text begins right of the mark's centre by more than
 * half the row's height: a mark is a row high at most, so it ends before the first letter. */
static void TT_Step(void) {
    static cstring_t const nodes[] = { "Standard-Einheiten-#", "Mensch-#", "Nahkampf-#" };
    float const h = (float)ed.lay[LAY_LABEL].height;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || tt_walk[tt_click]) {
            if (ed.doc.open && TE_Click(TT_T(tt_walk[tt_click]))) tt_click++;
            break;
        }
        te.stage++;
        break;
    case 1:
        if (!TE_Find(TT_T("Einheiten-#"))) break;
        FOR_LOOP(i, sizeof(nodes) / sizeof(*nodes)) {
            teText_t const *t = TE_Find(TT_T(nodes[i]));
            float const end = t ? TT_MarkEnd(t) : -1;
            T_ASSERT(t && end >= 0);
            if (!t || end < 0) continue;
            if (t->rect.x < end + h / 2)
                fprintf(stderr, "%s begins at %.1f, its mark's centre is at %.1f (row %.1f high)\n", t->text, t->rect.x,
                        end, h);
            T_ASSERT(t->rect.x >= end + h / 2);
        }
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, object_editor_tree_marks_stand_before_their_text) {
    FOR_LOOP(e, 2) {
        TE_Begin(TT_Step);
        Cvar_Set("fs_expansion", tt_editions[e].expansion);
        tt_ed = e, tt_click = 0;
        TE_Run(tt_editions[e].map);
        T_EQ(te.stage, 2u);
    }
    Cvar_Set("fs_expansion", "0");
}
