/*
 * test_editor_ai_water.c - ed_terrain's water over water (games/warcraft-3/editor/ed_ai_terrain.c,
 * docs/editor/ai-bridge.md): a river painted as overlapping circles keeps one depth and one surface. Each circle
 * took the layer of its centre as the ground to lower from, and a centre the circle before had flooded was a layer
 * down already: the second circle dug a layer deeper, under a surface a layer lower, below its banks' ground. The
 * commands run from the command buffer in the host's real loop, as a bridge request's lines do.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "test_editor.h"

static struct { cstring_t expansion, map; } const tw_editions[] = {
    { "0", TE_PATHING },
    { "1", TE_PATHING_TFT },
};

#define TW_MAX_VERTS 4096 // vertices; more than the pathing fixtures have

static uint32_t tw_ran, tw_layer;
static bool tw_wet[TW_MAX_VERTS]; /* the fixture's own water, which the circles' checks leave out */
static uint16_t tw_surface; /* the first circle's water level */

/* Commands into the buffer, and a cvar set after them: they all ran when tw_done has the count. */
static void TW_Run(cstring_t cmds) {
    char text[512];
    snprintf(text, sizeof(text), "%s\nset tw_done %u\n", cmds, ++tw_ran);
    Cbuf_AddText(text);
    te.stage++;
}

/* The vertex nearest a world point. */
static war3mapVertex_t TW_At(float x, float y) {
    w3eFile_t const *w3e = ed.doc.w3e;
    return Ed_Vertex((uint32_t)lroundf((x - w3e->center[0]) / TILE_SIZE), (uint32_t)lroundf((y - w3e->center[1]) / TILE_SIZE));
}

/* Every vertex the circles flooded: the layer under it and its water level are the ones given; the count. */
static uint32_t TW_Flooded(uint32_t layer, uint16_t surface) {
    uint32_t n = 0;
    FOR_LOOP(y, ed.doc.w3e->height) FOR_LOOP(x, ed.doc.w3e->width) {
        war3mapVertex_t const v = Ed_Vertex(x, y);
        if (!v.water || tw_wet[y * ed.doc.w3e->width + x]) continue;
        T_EQ(v.level, layer);
        T_EQ(v.waterlevel, surface);
        n++;
    }
    return n;
}

static void TW_Step(void) {
    if (Cvar_Integer("tw_done", 0) != (int)tw_ran || !ed.doc.open) return;
    switch (te.stage) {
    case 0:
        T_ASSERT(ed.doc.w3e->width * ed.doc.w3e->height <= TW_MAX_VERTS);
        FOR_LOOP(y, ed.doc.w3e->height) FOR_LOOP(x, ed.doc.w3e->width) tw_wet[y * ed.doc.w3e->width + x] = Ed_Vertex(x, y).water;
        T_ASSERT(!TW_At(0, 0).water);
        tw_layer = TW_At(0, 0).level;
        T_ASSERT(tw_layer >= 2); /* room for deep water below it */
        TW_Run("ed_terrain circle 0 0 192 water shallow");
        break;
    case 1:
        T_EQ(TW_At(0, 0).level, tw_layer - 1);
        tw_surface = TW_At(0, 0).waterlevel;
        T_ASSERT(TW_Flooded(tw_layer - 1, tw_surface) > 0);
        TW_Run("ed_terrain circle 128 0 192 water shallow"); /* its centre already under the first circle's water */
        break;
    case 2: { /* one layer down everywhere, one surface: the second circle dug to tw_layer - 2 before */
        uint32_t const one = TW_Flooded(tw_layer - 1, tw_surface);
        T_ASSERT(TW_At(256, 0).water);
        T_ASSERT(one > 0);
        TW_Run("ed_terrain circle 0 0 128 water deep"); /* deep over shallow: two layers under the same surface */
        break;
    }
    case 3:
        T_EQ(TW_At(0, 0).level, tw_layer - 2);
        T_EQ(TW_At(0, 0).waterlevel, tw_surface);
        TW_Run("ed_undo 3"); /* the map as it opened, so it closes without asking to save */
        break;
    case 4:
        T_ASSERT(!TW_At(0, 0).water);
        T_EQ(TW_At(0, 0).level, tw_layer);
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_ai_water, water_painted_over_water_keeps_its_depth_and_surface) {
    FOR_LOOP(e, sizeof(tw_editions) / sizeof(*tw_editions)) {
        tw_ran = 0;
        TE_Begin(TW_Step);
        Cvar_Set("fs_expansion", tw_editions[e].expansion);
        Cvar_Set("tw_done", "0");
        TE_Run(tw_editions[e].map);
        T_EQ(te.stage, 5u);
    }
    Cvar_Set("fs_expansion", "0");
}
