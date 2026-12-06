/*
 * test_editor_brushmark.c - a terrain brush in the viewport (games/warcraft-3/editor/ed_brushmark.c,
 * docs/editor/terrain.md) with test_editor.h's hand, in each edition, on the pathing maps: 9 by 9 vertices of flat
 * ground. The outline of the ground under the brush, and the status bar's line when a stroke changed nothing.
 */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_brushmark.h"
#include "games/warcraft-3/editor/ed_unit.h"

#define TM_TILE 128.0f // world units; a tile of the pathing maps, the step of TE_V

/* An edition and the brushes the fixture's [BrushSizes] give it: the square of row 1 is 3 vertices wide in ROC and 4
 * in TFT, the circle of row 2 is 4 and 5. */
static struct {
    cstring_t expansion, map;
    uint32_t square, circle;
} const tm_editions[] = {
    { "0", TE_PATHING, 3, 4 },
    { "1", TE_PATHING_TFT, 4, 5 },
};

static uint32_t tm_ed;    /* the edition of the running test */
static uint32_t tm_plain; /* outlined polygons a frame without a brush: the map's regions */
static char tm_text[2][ED_MAX_STRING];

/* One of the editor's own strings, as the file the build ships has it. */
static void TM_Own(cstring_t key, char *out) {
    char *own = Ed_ReadText("UI\\OpenWorkWorkEditStrings.txt");
    stbIniCache_t ini = { 0 };
    T_ASSERT(own && Stb_IniCacheLoadBuffer(&ini, own));
    cstring_t const text = own ? Stb_IniCacheFind(&ini, "OpenWorkWorkEditStrings", key) : NULL;
    T_ASSERT(text && text[0] && strcmp(text, key));
    snprintf(out, ED_MAX_STRING, "%s", text ? text : "");
    Stb_IniCacheFree(&ini), free(own);
}

/* The outline at a point: its corners, the box around them and the area inside (the shoelace sum). Every side runs
 * along x or along y, the last back to the first corner. */
typedef struct { uint32_t n; float x0, y0, x1, y1, area; } tmLine_t;

static tmLine_t TM_Outline(float x, float y) {
    float pts[ED_OUTLINE_PTS * 2];
    tmLine_t l = { Ed_BrushOutline(x, y, pts), 1e9f, 1e9f, -1e9f, -1e9f, 0 };
    FOR_LOOP(i, l.n) {
        float const *a = &pts[2 * i], *b = &pts[2 * ((i + 1) % l.n)];
        T_ASSERT(a[0] == b[0] || a[1] == b[1]); /* no length where two rows are as wide */
        l.x0 = MIN(l.x0, a[0]), l.y0 = MIN(l.y0, a[1]), l.x1 = MAX(l.x1, a[0]), l.y1 = MAX(l.y1, a[1]);
        l.area += (a[0] * b[1] - b[0] * a[1]) * 0.5f;
    }
    l.area = fabsf(l.area);
    return l;
}

/* The outlines of the edition's brushes: one vertex is the cell around it; a square its whole footprint, cut at the
 * map's corner; a circle less than the square around it; off the map none. */
static void TM_Shapes(void) {
    uint32_t const sq = tm_editions[tm_ed].square, ci = tm_editions[tm_ed].circle;
    float const odd = sq & 1 ? 0 : TM_TILE / 2, mid = TE_V(4) + odd; /* an even brush centres on a cell's middle */
    ed.brush.shape = 0, ed.brush.size = 0;
    tmLine_t l = TM_Outline(TE_V(4), TE_V(3));
    T_EQ(l.n, 4u);
    T_ASSERT(l.x0 == TE_V(4) - TM_TILE / 2 && l.x1 == TE_V(4) + TM_TILE / 2);
    T_ASSERT(l.y0 == TE_V(3) - TM_TILE / 2 && l.y1 == TE_V(3) + TM_TILE / 2);
    ed.brush.shape = 1, ed.brush.size = 1;
    l = TM_Outline(mid, mid);
    T_EQ(l.n, 4 * sq);
    T_ASSERT(l.x0 == mid - sq * TM_TILE / 2 && l.x1 == mid + sq * TM_TILE / 2);
    T_ASSERT(l.y0 == mid - sq * TM_TILE / 2 && l.y1 == mid + sq * TM_TILE / 2);
    T_ASSERT(l.area == sq * sq * TM_TILE * TM_TILE);
    l = TM_Outline(TE_V(0), TE_V(0)); /* the south-west corner: two columns and two rows of it are on the map */
    T_EQ(l.n, 8u);
    T_ASSERT(l.x0 == TE_V(0) - TM_TILE / 2 && l.x1 == TE_V(1) + TM_TILE / 2);
    T_ASSERT(l.y0 == TE_V(0) - TM_TILE / 2 && l.y1 == TE_V(1) + TM_TILE / 2);
    T_EQ(TM_Outline(TE_V(30), TE_V(4)).n, 0u);
    ed.brush.shape = 0, ed.brush.size = 2;
    l = TM_Outline(TE_V(4), TE_V(4));
    float const wide = (l.x1 - l.x0) / TM_TILE;
    T_ASSERT(wide == ci && l.y1 - l.y0 == l.x1 - l.x0);
    T_ASSERT(l.n > 4 && l.area < wide * wide * TM_TILE * TM_TILE && l.area > 0);
    ed.brush.size = 0;
}

static void TM_Over(uint32_t vx, uint32_t vy) {
    struct nk_vec2 p;
    T_ASSERT(Ed_Project(TE_V(vx), TE_V(vy), 0, &p));
    TE_Move(p.x, p.y);
}

/* No brush: no outline. A brush over the map: its outline, a dark line and a light one, and no dots. A ramp
 * brush on flat ground changes nothing and says a ramp needs a cliff; Plateau on flat ground says the ground already
 * is so; Raise changes it, and the line is gone; the brush put down, the outline is too. */
static void TM_Step(void) {
    switch (te.stage) {
    case 0:
        if (!ed.doc.open || !te.renders) break;
        TM_Own("OWWSTRING_STROKE_NOTHING", tm_text[0]), TM_Own("OWWSTRING_STROKE_NORAMP", tm_text[1]);
        T_ASSERT(strcmp(tm_text[0], tm_text[1]));
        TM_Shapes();
        TM_Over(4, 4), te.wait = 1, te.stage++;
        break;
    case 1:
        tm_plain = te.strokes;
        ed.brush.tool = BRUSH_RAMP, te.wait = 1, te.stage++;
        break;
    case 2:
        T_EQ(te.strokes, tm_plain + 2);
        T_EQ(te.circles, 0u);
        TE_Down(te.mx, te.my), te.wait = 1, te.stage++;
        break;
    case 3: TE_Up(), te.wait = 1, te.stage++; break;
    case 4:
        T_EQ(ed.doc.count, 0u);
        T_STREQ(ed.status, tm_text[1]);
        T_ASSERT(TE_Drawn(tm_text[1]));
        ed.brush.tool = BRUSH_PLATEAU, TE_Down(te.mx, te.my), te.wait = 1, te.stage++;
        break;
    case 5: TE_Up(), te.wait = 1, te.stage++; break;
    case 6:
        T_EQ(ed.doc.count, 0u);
        T_STREQ(ed.status, tm_text[0]);
        ed.brush.tool = BRUSH_RAISE, TE_Down(te.mx, te.my), te.wait = 1, te.stage++;
        break;
    case 7: TE_Up(), te.wait = 1, te.stage++; break;
    case 8:
        T_EQ(ed.doc.count, 1u);
        T_ASSERT(!strstr(ed.status, tm_text[0]) && !TE_Drawn(tm_text[0])); /* the first edit's own line may stand */
        Ed_Undo(), ed.brush.tool = -1, te.wait = 1, te.stage++;
        break;
    case 9:
        T_EQ(te.strokes, tm_plain);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, brush_is_outlined_and_a_stroke_that_changes_nothing_says_why) {
    FOR_LOOP(e, sizeof(tm_editions) / sizeof(*tm_editions)) {
        tm_ed = e;
        TE_Begin(TM_Step);
        Cvar_Set("fs_expansion", tm_editions[e].expansion);
        TE_Run(tm_editions[e].map);
        T_EQ(te.stage, 10u);
    }
    Cvar_Set("fs_expansion", "0");
}
