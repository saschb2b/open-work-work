/*
 * test_editor_ai_pond.c - ed_terrain's pond and sea (games/warcraft-3/editor/ed_ai_terrain.c,
 * docs/editor/ai-bridge.md): water in a basin dug into the ground under one flat surface, the cliff layers as they
 * were. water lowers whole layers, so every shore of a pond painted with it was a cliff face a tile wide. The
 * commands run from the command buffer in the host's real loop, as a bridge request's lines do.
 */
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "test_editor.h"
#include "games/warcraft-3/common/terrain.h"
#include "games/warcraft-3/common/w3_pathing.h"

static struct { cstring_t expansion, map; } const tp_editions[] = {
    { "0", TE_PATHING },
    { "1", TE_PATHING_TFT },
};

#define TP_SHALLOW 52.0f // world units; W3_PATH_DEEP, the depth past which water is deep

static uint32_t tp_ran;
#define TP_MAX_VERTS 4096 // vertices; more than the pathing fixtures have

static uint8_t tp_level[TP_MAX_VERTS]; /* each vertex's cliff layer before any pond */
static uint16_t tp_surface; /* the first pond's water level */

static void TP_Run(cstring_t cmds) {
    char text[512];
    T_ASSERT(snprintf(text, sizeof(text), "%s\nset tp_done %u\n", cmds, ++tp_ran) < (int)sizeof(text));
    Cbuf_AddText(text);
    te.stage++;
}

static war3mapVertex_t TP_At(float x, float y) {
    w3eFile_t const *w3e = ed.doc.w3e;
    return Ed_Vertex((uint32_t)lroundf((x - w3e->center[0]) / TILE_SIZE), (uint32_t)lroundf((y - w3e->center[1]) / TILE_SIZE));
}

/* Water over a vertex's ground in world units, as pathing measures it (w3_pathing.c's W3_Depth). */
static float TP_Depth(war3mapVertex_t v) {
    float const slk = W3_TilesetWater(Ed_PathTables(), (char)ed.doc.w3e->tileset, NULL);
    float const ground = ((float)v.accurate_height - 0x2000) / 4.0f + (float)v.level * TILE_SIZE - HEIGHT_COR;
    return W3_WaterSurfaceHeight(v.waterlevel, slk) - ground;
}

/* The vertices whose cliff layer is not the one tp_level kept: none, a pond digs no cliffs. */
static uint32_t TP_Recliffed(void) {
    uint32_t n = 0;
    FOR_LOOP(y, ed.doc.w3e->height) FOR_LOOP(x, ed.doc.w3e->width) n += Ed_Vertex(x, y).level != tp_level[y * ed.doc.w3e->width + x];
    return n;
}

static void TP_Step(void) {
    if (Cvar_Integer("tp_done", 0) != (int)tp_ran || !ed.doc.open) return;
    switch (te.stage) {
    case 0:
        TP_Run("ed_terrain circle 0 0 640 water dry");
        break;
    case 1:
        T_ASSERT(ed.doc.w3e->width * ed.doc.w3e->height <= TP_MAX_VERTS);
        FOR_LOOP(y, ed.doc.w3e->height) FOR_LOOP(x, ed.doc.w3e->width) tp_level[y * ed.doc.w3e->width + x] = (uint8_t)Ed_Vertex(x, y).level;
        T_ASSERT(!TP_At(0, 0).water);
        TP_Run("ed_terrain circle 0 0 384 pond 40 0");
        break;
    case 2: { /* shallow water over the bed's tile, a gentle slope up to dry banks */
        war3mapVertex_t const mid = TP_At(0, 0);
        T_ASSERT(mid.water);
        T_ASSERT(TP_Depth(mid) > 20 && TP_Depth(mid) < TP_SHALLOW);
        T_EQ(mid.ground, 0u);
        T_ASSERT(!TP_At(512, 0).water);
        T_EQ(TP_Recliffed(), 0u);
        tp_surface = mid.waterlevel;
        TP_Run("ed_terrain circle 256 0 256 pond"); /* its centre under the first pond's water */
        break;
    }
    case 3:
        T_EQ(TP_At(256, 0).waterlevel, tp_surface); /* one pond, one surface */
        T_EQ(TP_At(0, 0).waterlevel, tp_surface);
        TP_Run("ed_terrain circle 0 0 320 sea");
        break;
    case 4:
        T_ASSERT(TP_Depth(TP_At(0, 0)) > TP_SHALLOW); /* a sea's middle is deep */
        T_EQ(TP_At(0, 0).waterlevel, tp_surface);
        T_EQ(TP_Recliffed(), 0u);
        TP_Run("ed_undo 4"); /* the map as it opened, so it closes without asking to save */
        break;
    case 5:
        TE_Close(), te.stage++;
        break;
    }
}

TEST(editor_ai_pond, ponds_and_seas_lie_in_basins_without_cliffs_under_one_surface) {
    FOR_LOOP(e, sizeof(tp_editions) / sizeof(*tp_editions)) {
        tp_ran = 0;
        TE_Begin(TP_Step);
        Cvar_Set("fs_expansion", tp_editions[e].expansion);
        Cvar_Set("tp_done", "0");
        TE_Run(tp_editions[e].map);
        T_EQ(te.stage, 6u);
    }
    Cvar_Set("fs_expansion", "0");
}
