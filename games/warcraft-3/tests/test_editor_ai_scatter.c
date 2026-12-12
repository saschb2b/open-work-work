/*
 * test_editor_ai_scatter.c - ed_scatter (games/warcraft-3/editor/ed_ai_scatter.c, docs/editor/ai-scatter.md):
 * doodads strewn over a shape where the ground takes them, as one edit. Around a pond, objects that stand go on dry
 * ground only, apart by the spacing asked for; one that floats (the fixture's XNon) goes on the water only. The
 * commands run from the command buffer in the host's real loop, as a bridge request's lines do.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "test_editor.h"

static struct { cstring_t expansion, map; } const ts_editions[] = {
    { "0", TE_PATHING },
    { "1", TE_PATHING_TFT },
};

#define TS_SPACING 64.0f // world units; the spacing the first scatter asks for

static uint32_t ts_ran, ts_before, ts_after, ts_done;

static void TS_Run(cstring_t cmds) {
    char text[512];
    T_ASSERT(snprintf(text, sizeof(text), "%s\nset ts_done %u\n", cmds, ++ts_ran) < (int)sizeof(text));
    Cbuf_AddText(text);
    te.stage++;
}

static edList_t const *TS_Doodads(void) { return Ed_List(LAYER_DOODADS); }
static dooDoodad_t const *TS_Doodad(uint32_t i) { return &((dooDoodad_t const *)TS_Doodads()->recs)[i]; }

/* How many corners of the cell under a point are under water. */
static uint32_t TS_Wet(float const pos[2]) {
    w3eFile_t const *w3e = ed.doc.w3e;
    uint32_t const cx = (uint32_t)floorf((pos[0] - w3e->center[0]) / TILE_SIZE);
    uint32_t const cy = (uint32_t)floorf((pos[1] - w3e->center[1]) / TILE_SIZE);
    uint32_t n = 0;
    FOR_LOOP(i, 4) n += Ed_Vertex(cx + (i & 1), cy + (i >> 1)).water != 0;
    return n;
}

static void TS_Step(void) {
    if (Cvar_Integer("ts_done", 0) != (int)ts_ran || !ed.doc.open) return;
    switch (te.stage) {
    case 0:
        TS_Run("ed_terrain circle 0 0 640 water dry\ned_terrain circle 0 0 320 water shallow");
        break;
    case 1:
        ts_before = ARRAY_COUNT(TS_Doodads()->recs), ts_done = ed.doc.done;
        TS_Run("ed_scatter XRoc,XFix circle 0 0 600 30 64 7");
        break;
    case 2: /* dry ground only, apart, as one edit */
        ts_after = ARRAY_COUNT(TS_Doodads()->recs);
        T_ASSERT(ts_after > ts_before + 20);
        T_EQ(ed.doc.done, ts_done + 1);
        for (uint32_t i = ts_before; i < ts_after; i++) {
            T_EQ(TS_Wet(TS_Doodad(i)->pos), 0u);
            for (uint32_t j = ts_before; j < i; j++)
                T_ASSERT(hypotf(TS_Doodad(i)->pos[0] - TS_Doodad(j)->pos[0], TS_Doodad(i)->pos[1] - TS_Doodad(j)->pos[1]) >= TS_SPACING);
        }
        TS_Run("ed_scatter XNon circle 0 0 600 10 0 7");
        break;
    case 3: /* the floating one on water only */
        T_ASSERT(ARRAY_COUNT(TS_Doodads()->recs) > ts_after);
        for (uint32_t i = ts_after; i < ARRAY_COUNT(TS_Doodads()->recs); i++) T_EQ(TS_Wet(TS_Doodad(i)->pos), 4u);
        TS_Run("ed_scatter XRoc rect 0 0 64 64 5 0 0\ned_scatter NOPE circle 0 0 100 5");
        break;
    case 4:
        TS_Run("ed_undo 5"); /* the map as it opened, so it closes without asking to save */
        break;
    case 5:
        T_EQ(ARRAY_COUNT(TS_Doodads()->recs), ts_before);
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_ai_scatter, doodads_strewn_where_the_ground_takes_them_as_one_edit) {
    FOR_LOOP(e, sizeof(ts_editions) / sizeof(*ts_editions)) {
        ts_ran = 0;
        TE_Begin(TS_Step);
        Cvar_Set("fs_expansion", ts_editions[e].expansion);
        Cvar_Set("ts_done", "0");
        TE_Run(ts_editions[e].map);
        T_EQ(te.stage, 6u);
    }
    Cvar_Set("fs_expansion", "0");
}
