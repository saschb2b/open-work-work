/*
 * test_editor_state.c - ed_state (games/warcraft-3/editor/ed_control.c, docs/editor/scripted-control.md) with each
 * palette of the Layer menu shown. The command runs from the command buffer in the host's real loop, as a script's
 * line does; the step reads the same line through Ed_StateLine.
 */
#include <stdio.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/editor/ed_control.h"
#include "games/warcraft-3/editor/ed_doodad.h"
#include "games/warcraft-3/editor/ed_region.h"

#define TS_STATE 1024 // bytes; ed_state's line, as test_editor_control.c reads it

/* An edition's pathing map, the letter its fixture strings end in and its Layer menu's Regions item (Reign of Chaos's
 * fixture leaves WESTRING_MENU_REGIONS out, so the item shows the key). */
static struct {
    cstring_t expansion, map;
    char letter;
    cstring_t regions;
} const ts_editions[] = {
    { "0", TE_PATHING, 'R', "WESTRING_MENU_REGIONS" },
    { "1", TE_PATHING_TFT, 'X', "Gebiete-X" },
};

static uint32_t ts_edition;
static uint32_t ts_ran; /* ed_state commands the buffer was handed: ts_done counts them as they return */

/* A fixture string with the edition's letter for each '?'. */
static cstring_t TS_S(cstring_t text) {
    static char buf[4][ED_MAX_STRING];
    static uint32_t n;
    char *s = buf[n++ & 3];
    snprintf(s, sizeof(buf[0]), "%s", text);
    for (char *q = s; (q = strchr(q, '?')) != NULL;) *q = ts_editions[ts_edition].letter;
    return s;
}

/* ed_state into the command buffer, and a cvar set after it: the command came back when ts_done has the count. */
static void TS_State(void) {
    char text[64];
    snprintf(text, sizeof(text), "ed_state\nset ts_done %u\n", ++ts_ran);
    Cbuf_AddText(text);
    te.stage++;
}

/* The Layer menu's Regions shows the Region palette and its Cameras the Camera palette; ed_state runs with each shown
 * and names it. With the Region palette's Add chosen, what a drag on the map places is a region. */
static void TS_Step(void) {
    char state[TS_STATE];
    float x, y;
    if (Cvar_Integer("ts_done", 0) != (int)ts_ran) return; /* the last ed_state has not run yet */
    if (ed.doc.open) Ed_StateLine(state, sizeof(state));
    switch (te.stage) {
    case 0: if (ed.doc.open && TE_Click(TS_S("Ebene-?"))) te.stage++; break;
    case 1: if (TE_Click(ts_editions[ts_edition].regions)) te.stage++; break;
    case 2: if (TE_Find(TS_S("Gebiet-Palette-?"))) TS_State(); break;
    case 3:
        T_EQ(edd.palette, PALETTE_REGIONS);
        T_ASSERT(strstr(state, " palette=regions brush=none ") && strstr(state, " object=none "));
        if (TE_Icon(TS_S("TestLocation-?"), &x, &y)) TE_Down(x, y), te.release = true, te.stage++;
        break;
    case 4: if (edr.add) TS_State(); break;
    case 5:
        T_ASSERT(strstr(state, " palette=regions brush=none ") && strstr(state, " object=region "));
        if (TE_Click(TS_S("Ebene-?"))) te.stage++;
        break;
    case 6: if (TE_Click(TS_S("Kameras-?"))) te.stage++; break;
    case 7: if (TE_Find(TS_S("Kamera-Palette-?"))) TS_State(); break;
    case 8:
        T_EQ(edd.palette, PALETTE_CAMERAS);
        T_ASSERT(strstr(state, " palette=cameras brush=none ") && strstr(state, " object=none "));
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor, ed_state_names_the_region_and_camera_palettes) {
    FOR_LOOP(e, sizeof(ts_editions) / sizeof(*ts_editions)) {
        ts_edition = e, ts_ran = 0;
        TE_Begin(TS_Step);
        Cvar_Set("fs_expansion", ts_editions[e].expansion);
        Cvar_Set("ts_done", "0");
        TE_Run(ts_editions[e].map);
        T_EQ(te.stage, 9u);
        T_EQ(ts_ran, 3u);
    }
    Cvar_Set("fs_expansion", "0");
}
