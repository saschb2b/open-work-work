/*
 * test_editor_scale.c - the editor's UI scale (games/warcraft-3/editor/ed_scale.c, docs/editor/ui-scale.md): at 200%
 * the editor lays out in editor pixels, half the window's, with the same 13-pixel font (baked at 26 for sharp text);
 * clicks and the map's picking arrive in window pixels and land where they are drawn. The scale is ed_scale when set,
 * else the desktop's (EdGL_Scale, the stand-in's te.desktop), 1 to ED_MAX_SCALE.
 */
#include <string.h>

#include "test_editor.h"

#define TS_MAP "Maps\\Codec\\RoC.w3m"
#define TS_STATUS "Maps\\Codec\\RoC.w3m   Doodads-R: 3" // the status bar's start once the map is open

/* ed_gl.c's EdGL_Scale in the test build: the desktop's scale the test sets, 1 when it sets none. */
float EdGL_Scale(void) { return te.desktop > 0 ? te.desktop : 1.0f; }

/* The text drawn that starts with prefix. */
static teText_t const *TS_Starts(cstring_t prefix) {
    FOR_LOOP(i, te.num_texts) if (!strncmp(te.texts[i].text, prefix, strlen(prefix))) return &te.texts[i];
    return NULL;
}

/* At ed_scale 2: the status bar sits at the bottom of a 640x360 layout in 13-pixel text; a click at the window pixel
 * under the File menu's title (twice its editor pixel) opens it; the pointer at the window's middle is the editor's
 * middle and finds the ground the window's middle has. */
static void TS_StepScaled(void) {
    teText_t const *t;
    vec3_t got, want;
    switch (te.stage) {
    case 0:
        if (!(t = TS_Starts(TS_STATUS))) break;
        T_EQ(ed.window.width, (uint32_t)TE_WINDOW_W / 2);
        T_EQ(ed.window.height, (uint32_t)TE_WINDOW_H / 2);
        T_ASSERT(t->rect.y + t->rect.h <= TE_WINDOW_H / 2 && t->rect.y >= TE_WINDOW_H / 2 - ED_STATUS_H);
        T_ASSERT(ed.nk->style.font->height == ED_FONT_SIZE); /* laid out at 13 though baked at 26 */
        T_NOT_NULL(t = TE_Find("Datei-R"));
        TE_Down((t->rect.x + t->rect.w / 2) * 2, (t->rect.y + t->rect.h / 2) * 2), te.release = true, te.stage++;
        break;
    case 1:
        if (!TE_Find("Karte öffnen-R ...")) break;
        TE_Key(SDLK_ESCAPE, 0), te.stage++;
        break;
    case 2:
        if (TE_Find("Karte öffnen-R ...")) break;
        TE_Move(TE_WINDOW_W / 2, TE_WINDOW_H / 2), te.stage++;
        break;
    case 3:
        T_ASSERT(ed.pointer.x == TE_WINDOW_W / 4 && ed.pointer.y == TE_WINDOW_H / 4);
        T_ASSERT(Ed_Trace(ed.pointer.x, ed.pointer.y, &got));
        T_ASSERT(re.TraceLocation(&ed.view, TE_WINDOW_W / 2, TE_WINDOW_H / 2, &want));
        T_ASSERT(got.x == want.x && got.y == want.y);
        TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
        break;
    }
}

TEST(editor, ui_scale_lays_out_in_editor_pixels) {
    TE_Begin(TS_StepScaled);
    Cvar_Set("ed_scale", "2");
    TE_Run(TS_MAP);
    Cvar_Set("ed_scale", "0");
    T_EQ(te.stage, 4u);
}

/* The first frame's scale and layout; then Ctrl+Q. */
static float ts_want;
static void TS_StepFirst(void) {
    if (te.stage) return;
    T_ASSERT(ed.scale == ts_want);
    T_EQ(ed.window.width, (uint32_t)(TE_WINDOW_W / ts_want));
    TE_Key(SDLK_q, KMOD_LCTRL), te.stage++;
}

/* The desktop's 150% when ed_scale is not set, ed_scale over it, and ed_scale past 400% held there. */
TEST(editor, ui_scale_comes_from_the_desktop_or_ed_scale) {
    static struct { cstring_t set; float desktop, want; } const cases[] = {
        { "0", 1.5f, 1.5f },
        { "1", 2.0f, 1.0f },
        { "9", 1.0f, ED_MAX_SCALE },
    };
    FOR_LOOP(i, sizeof(cases) / sizeof(*cases)) {
        TE_Begin(TS_StepFirst);
        te.desktop = cases[i].desktop, ts_want = cases[i].want;
        Cvar_Set("ed_scale", cases[i].set);
        TE_Run(NULL);
        T_EQ(te.stage, 1u);
    }
    Cvar_Set("ed_scale", "0");
}
