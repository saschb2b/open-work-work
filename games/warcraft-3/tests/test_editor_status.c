/*
 * test_editor_status.c - the status bar's line about the pointer, the tool and the selection
 * (games/warcraft-3/editor/ed_status.c, docs/editor/shell.md) with test_editor.h's hand, in each edition, on the
 * pathing maps: their vertex (2, 6) is a cliff layer above the others, their first doodad is the wall XTst.
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_doodad.h"

#define TB_NEAR 4 // world units; how far the point shown may be from the vertex the pointer was put on: a pixel is 2

static struct {
    cstring_t expansion;
    char tag;
    cstring_t map;
} const tb_editions[] = {
    { "0", 'R', TE_PATHING },
    { "1", 'X', TE_PATHING_TFT },
};

static uint32_t tb_ed; /* the edition of the running test */

static cstring_t TB_T(cstring_t text) {
    static char out[4][ED_MAX_STRING];
    static uint32_t next;
    return TE_Tagged(text, tb_editions[tb_ed].tag, out[next++ % 4], ED_MAX_STRING);
}

/* The pointer on the ground over a vertex of the map. */
static void TB_Over(uint32_t vx, uint32_t vy) {
    struct nk_vec2 p;
    T_ASSERT(Ed_Project(TE_V(vx), TE_V(vy), 0, &p));
    TE_Move(p.x, p.y);
}

/* The point the bar shows, when it shows one. */
static bool TB_Point(long *x, long *y) {
    cstring_t const label = TB_T("Punkt-#: (");
    FOR_LOOP(i, te.num_texts) {
        cstring_t const at = strstr(te.texts[i].text, label);
        if (at) return sscanf(at + strlen(label), "%ld, %ld", x, y) == 2;
    }
    return false;
}

/* The wall's name as the Doodad palette lists it. */
static cstring_t TB_Wall(void) {
    FOR_EACH_ARRAY(edObject_t, o, edd.objects) if (!memcmp(&o->row->id, "XTst", 4)) return o->name;
    return "";
}

/* The pointer over the raised vertex: its point and cliff level, no brush and no selection. A height brush chosen and
 * the pointer over a vertex of the ground's layer: that level and the brush's name. A doodad selected instead: its
 * name. An error then stands beside the line, not in its place; off the map the point goes. */
static void TB_Step(void) {
    char sel[3 * ED_MAX_STRING];
    long x, y;
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !te.renders) break;
        T_ASSERT(!TE_Drawn(TB_T("Punkt-#")) && !TE_Drawn(TB_T("Pinsel-#")) && !TE_Drawn(TB_T("Auswahl-#")));
        TB_Over(2, 6), te.stage++;
        break;
    case 1:
        if (!TB_Point(&x, &y)) break;
        T_ASSERT(labs(x - (long)TE_V(2)) <= TB_NEAR && labs(y - (long)TE_V(6)) <= TB_NEAR);
        T_ASSERT(TE_Drawn(TB_T("Klippenebene-#: 3")));
        T_ASSERT(!TE_Drawn(TB_T("Pinsel-#")) && !TE_Drawn(TB_T("Auswahl-#")));
        ed.brush.tool = BRUSH_RAISE, TB_Over(2, 3), te.stage++;
        break;
    case 2:
        if (!TE_Drawn(TB_T("Klippenebene-#: 2"))) break;
        T_ASSERT(TB_Point(&x, &y) && labs(x - (long)TE_V(2)) <= TB_NEAR && labs(y - (long)TE_V(3)) <= TB_NEAR);
        T_ASSERT(TE_Drawn(TB_T("Pinsel-#: Erhöhen-#")));
        ed.brush.tool = -1, ed.sel = (edPick_t){ LAYER_DOODADS, 0 }, te.wait = 1, te.stage++;
        break;
    case 3:
        T_ASSERT(TB_Wall()[0]);
        snprintf(sel, sizeof(sel), "%s%s", TB_T("Auswahl-#: "), TB_Wall());
        T_ASSERT(TE_Drawn(sel) && !TE_Drawn(TB_T("Pinsel-#")));
        Ed_Fail(S_ERROR_CANTOPEN, "x", "the test's"), te.wait = 1, te.stage++;
        break;
    case 4:
        T_ASSERT(TE_Find(TB_T("Datei kann nicht geöffnet werden-# (x)")) != NULL);
        T_ASSERT(TE_Drawn(TB_T("Auswahl-#: ")) && TB_Point(&x, &y));
        TE_Move(2, 2), te.stage++; /* the menu bar */
        break;
    case 5:
        if (TB_Point(&x, &y)) break;
        T_ASSERT(TE_Drawn(TB_T("Auswahl-#: ")));
        ed.status[0] = '\0', TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, status_bar_names_the_point_the_brush_and_the_selection) {
    FOR_LOOP(e, sizeof(tb_editions) / sizeof(*tb_editions)) {
        tb_ed = e;
        TE_Begin(TB_Step);
        Cvar_Set("fs_expansion", tb_editions[e].expansion);
        TE_Run(tb_editions[e].map);
        T_EQ(te.stage, 6u);
    }
    Cvar_Set("fs_expansion", "0");
}
