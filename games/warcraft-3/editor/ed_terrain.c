/*
 * ed_terrain.c - World Editor's terrain brushes on war3map.w3e (docs/editor.md): the height brushes Raise, Lower,
 * Plateau, Noise and Smooth in [HeightBrushes]' row order, Apply Texture's ground tiles, Blight and the boundary
 * (Boundary, Remove Boundary), and Apply Cliff's layers, water and ramps, as a circle or a square of the size the
 * terrain palette chose. A press starts a stroke that applies the brush again every tick while the button is down, and
 * a texture or a cliff brush also wherever the pointer moves; let go, the vertices it changed (with the layers a cliff
 * brush moved around it) become one edit in the history, which also carries the doodads and units standing on them up
 * or down with the ground and rebuilds the pathing around them (ed_path.c). The renderer redraws the terrain from the
 * encoded file and the rectangle of vertices an application or an undo can have changed (re->UpdateMapFilePart), so a
 * stroke costs what it touches on a map of any size, and the blight from the document's blight mask.
 */
#include "ed_local.h"
#include "games/warcraft-3/common/w3_placing.h"
#include <math.h>
#include "games/warcraft-3/common/terrain.h"
#include "games/warcraft-3/common/war3map_vertices.h"

#define ED_BRUSH_DOT 3.0f    // pixels; half the side of the mark on each vertex under the brush
#define ED_GROUND_ZERO 0x2000 // raw height of ground zero, DECODE_HEIGHT's bias: Smooth weighs heights from it
#define ED_RAW_UNIT 4        // raw height units per world unit: DECODE_HEIGHT's divisor, for a water level from a layer
#define ED_VARIATION 0x1F    // a vertex's ground variation: five bits of its detail byte, a [TerrainCellRarity] id
#define ED_OFF_MAP 0xFFFF    // raw height; a brush's ring past the map's edge: above any vertex's 14 bits, never averaged
#define ED_WATER_LEVEL 0x3FFF // a vertex's water level: the low 14 bits of its second word, the map-edge flag above
#define ED_LAYER 0x0F        // a vertex's cliff layer: its cliff byte's low four bits, the cliff type the high four
#define ED_SETTLE_REACH ((ED_MAX_LAYER + ED_LAYER_SPAN - 1) / ED_LAYER_SPAN) // vertices; how far around a cliff brush
                             // Ed_Settle can move a layer: the layers there are, a span to a vertex
#define ED_BLIGHT_REACH 2    // vertices; how far from a changed vertex the renderer's blight can change: it keeps
                             // blight off the corners of a cliff's tiles, which it classifies from the vertices around

_Static_assert(offsetof(w3eVertex_t, height) == 0 && offsetof(w3eVertex12_t, height) == 0,
               "the brushes read a vertex's height as its first two bytes in both versions");
_Static_assert(offsetof(w3eVertex_t, water) == 2 && offsetof(w3eVertex12_t, water) == 2,
               "the water brushes write a vertex's water level as its second two bytes in both versions");

static struct nk_color const ed_brush_dot = { 255, 255, 255, 220 };

/* Where a vertex keeps its ground tile, its flags, its ground variation (shifted up in its detail byte) and its cliff
 * byte, in war3map.w3e version 11 and in version 12, as war3map_vertices.h's W3E_DecodeVertex reads them. */
static struct {
    size_t ground, detail, cliff;
    uint16_t tile, ramp, blight, water, boundary;
    uint8_t shift;
} const ed_bits[2] = {
    { offsetof(w3eVertex_t, ground), offsetof(w3eVertex_t, detail), offsetof(w3eVertex_t, cliff), 0x0F, 0x10, 0x20,
      0x40, 0x80, 0 },
    { offsetof(w3eVertex12_t, ground), offsetof(w3eVertex12_t, detail), offsetof(w3eVertex12_t, cliff), 0x3F, 0x40,
      0x80, 0x100, 0x200, 3 },
};

/* Apply Cliff's layer brushes from BRUSH_DEC_TWO: the layer each gives the brush's vertices against the one the stroke
 * began on, and whether it floods them. The 1.29.2 maps' water vertices lie one layer (shallow, 38.4 units under the
 * surface with the usual Water.slk -0.7) or two layers (deep, 166.4 under it) below a water level that is the ground of
 * a layer, so Shallow and Deep Water lower the ground one and two layers under a surface at the layer pressed on. */
static struct { int8_t delta; bool water; } const ed_cliff_tools[] = {
    { -2, false },
    { -1, false },
    { 0, false },
    { 1, false },
    { 2, false },
    { -2, true },
    { -1, true },
};
_Static_assert(sizeof(ed_cliff_tools) / sizeof(*ed_cliff_tools) == BRUSH_RAMP - BRUSH_DEC_TWO,
               "one row for each of Apply Cliff's layer brushes");

/* The vertices one application covers: n by n from x0, y0; the centre the fall-off counts from. */
typedef struct {
    int32_t x0, y0, n;
    float cx, cy;
    bool square;
} edFoot_t;

uint32_t Ed_VertSize(void) { return ed.doc.w3e->version >= 12 ? sizeof(w3eVertex12_t) : sizeof(w3eVertex_t); }
uint8_t *Ed_Verts(void) {
    return ed.doc.w3e->version >= 12 ? (uint8_t *)ed.doc.w3e->verts12 : (uint8_t *)ed.doc.w3e->verts;
}
size_t Ed_VertBytes(void) { return (size_t)ed.doc.w3e->width * ed.doc.w3e->height * Ed_VertSize(); }
uint8_t *Ed_Vert(uint8_t *verts, uint32_t x, uint32_t y) {
    return verts + ((size_t)y * ed.doc.w3e->width + x) * Ed_VertSize();
}
uint16_t Ed_Height(uint32_t x, uint32_t y) {
    uint8_t const *v = Ed_Vert(Ed_Verts(), x, y);
    return (uint16_t)(v[0] | v[1] << 8);
}
static void Ed_SetHeight(uint32_t x, uint32_t y, uint16_t h) {
    uint8_t *v = Ed_Vert(Ed_Verts(), x, y);
    v[0] = (uint8_t)h, v[1] = (uint8_t)(h >> 8);
}

/* The brush at a world point: an odd size centres on the nearest vertex, an even one on the nearest cell's middle.
 * [BrushShapes] row 0 is the circle with [BrushSizes00], row 1 the square with [BrushSizes01]. */
static edFoot_t Ed_Footprint(float x, float y) {
    w3eFile_t const *w3e = ed.doc.w3e;
    edPalette_t const *sizes = &ed.pal[PAL_SIZE_CIRCLE + ed.brush.shape];
    int32_t const n = ed.brush.size < sizes->count ? MAX(1, (int32_t)sizes->rows[ed.brush.size].value) : 1;
    float const gx = (x - w3e->center[0]) / TILE_SIZE, gy = (y - w3e->center[1]) / TILE_SIZE;
    int32_t const x0 = (int32_t)lroundf(gx - (n - 1) * 0.5f), y0 = (int32_t)lroundf(gy - (n - 1) * 0.5f);
    return (edFoot_t){ x0, y0, n, x0 + (n - 1) * 0.5f, y0 + (n - 1) * 0.5f, ed.brush.shape == 1 };
}

/* How much of one application vertex (x, y) takes: 1 at the centre, falling off towards the edge; 0 outside a circle
 * as wide as the size, or off the map. */
static float Ed_Weight(edFoot_t const *f, int32_t x, int32_t y) {
    float const dx = fabsf(x - f->cx), dy = fabsf(y - f->cy), r = f->n * 0.5f;
    float const d = f->square ? MAX(dx, dy) : sqrtf(dx * dx + dy * dy), t = d / (r + 0.5f);
    if (x < 0 || y < 0 || x >= (int32_t)ed.doc.w3e->width || y >= (int32_t)ed.doc.w3e->height) return 0;
    return !f->square && d > r ? 0 : 1 - t * t;
}

/* Noise's numbers, -1 to 1, from the brushes' generator (W3_Rand, as the placements'). */
static float Ed_Random(void) { return (float)W3_Rand(&ed.brush.rng) / (float)(1u << 23) - 1.0f; }

/* A cell id for a painted vertex, drawn by [TerrainCellRarity]'s weights (rarity_sum is not 0). */
static uint8_t Ed_Cell(void) {
    uint32_t pick = W3_Rand(&ed.brush.rng) % ed.rarity_sum;
    uint8_t id = 0;
    while (pick >= ed.rarity[id]) pick -= ed.rarity[id++];
    return id;
}

static bool Ed_IsV12(void) { return ed.doc.w3e->version >= 12; }
static bool Ed_OnMap(int32_t x, int32_t y) {
    return x >= 0 && y >= 0 && x < (int32_t)ed.doc.w3e->width && y < (int32_t)ed.doc.w3e->height;
}
static uint16_t Ed_GroundWord(uint8_t const *v) {
    size_t const at = ed_bits[Ed_IsV12()].ground;
    return (uint16_t)(v[at] | (Ed_IsV12() ? v[at + 1] << 8 : 0));
}
static void Ed_SetGroundWord(uint8_t *v, uint16_t g) {
    size_t const at = ed_bits[Ed_IsV12()].ground;
    v[at] = (uint8_t)g;
    if (Ed_IsV12()) v[at + 1] = (uint8_t)(g >> 8);
}

/* Vertex (x, y) as the game and the renderer read it. */
war3mapVertex_t Ed_Vertex(uint32_t x, uint32_t y) {
    war3mapVertex_t v;
    W3E_DecodeVertex(Ed_Vert(Ed_Verts(), x, y), ed.doc.w3e->version, &v);
    return v;
}

/* A vertex's cliff layer; a new one takes its ramp flag away, as the ramp it was part of is gone. True when it
 * changed. */
static bool Ed_SetLayer(uint32_t x, uint32_t y, uint32_t layer) {
    uint8_t *v = Ed_Vert(Ed_Verts(), x, y), *cliff = v + ed_bits[Ed_IsV12()].cliff;
    if ((*cliff & ED_LAYER) == layer) return false;
    *cliff = (uint8_t)((*cliff & ~ED_LAYER) | layer);
    Ed_SetGroundWord(v, Ed_GroundWord(v) & ~ed_bits[Ed_IsV12()].ramp);
    return true;
}

/* Sets or clears one of a vertex's flags (ed_bits' ramp, blight, water). True when it changed. */
static bool Ed_SetFlag(uint32_t x, uint32_t y, uint16_t flag, bool on) {
    uint8_t *v = Ed_Vert(Ed_Verts(), x, y);
    uint16_t const was = Ed_GroundWord(v), g = on ? was | flag : was & ~flag;
    Ed_SetGroundWord(v, g);
    return g != was;
}

/* A vertex's ground tile, its flags and variation kept (Replace Tiles, Modify Tileset). */
void Ed_SetTile(uint32_t x, uint32_t y, uint32_t tile) {
    uint8_t *v = Ed_Vert(Ed_Verts(), x, y);
    uint16_t const mask = ed_bits[Ed_IsV12()].tile;
    Ed_SetGroundWord(v, (uint16_t)((Ed_GroundWord(v) & ~mask) | (tile & mask)));
}

/* A vertex's cliff type, the high four bits of its cliff byte, its layer kept (Replace Cliff Type, Modify Tileset). */
void Ed_SetCliffType(uint32_t x, uint32_t y, uint32_t cliff) {
    uint8_t *c = Ed_Vert(Ed_Verts(), x, y) + ed_bits[Ed_IsV12()].cliff;
    *c = (uint8_t)((cliff & 0x0F) << 4 | (*c & ED_LAYER));
}

/* A vertex's water level, its map-edge flag kept. True when it changed. */
static bool Ed_SetWater(uint32_t x, uint32_t y, uint16_t level) {
    uint8_t *v = Ed_Vert(Ed_Verts(), x, y);
    uint16_t const was = (uint16_t)(v[2] | v[3] << 8), to = (uint16_t)((was & ~ED_WATER_LEVEL) | level);
    v[2] = (uint8_t)to, v[3] = (uint8_t)(to >> 8);
    return to != was;
}

/* One vertex under Apply Texture. A tile becomes its ground and takes its blight away; where the ground was another
 * tile, the vertex draws its cell from [TerrainCellRarity], so a held brush does not reshuffle what it painted. Blight
 * and Boundary set the vertex's flag, Remove Boundary clears the boundary's. True when the vertex changed.
 * TODO: World Editor 1.29.2 is not compared for whether painting a tile over itself draws a new cell, whether a tile
 * takes blight or the boundary away (here only blight), and whether Boundary takes blight away; the 1.29.2 maps show
 * only the cells' frequencies, which [TerrainCellRarity] gives. */
static bool Ed_Paint(edBrush_t tool, uint32_t x, uint32_t y) {
    uint8_t *v = Ed_Vert(Ed_Verts(), x, y);
    bool const v12 = Ed_IsV12();
    uint16_t const was = Ed_GroundWord(v), tile = ed_bits[v12].tile, blight = ed_bits[v12].blight;
    uint16_t const flag = tool == BRUSH_BLIGHT ? blight : ed_bits[v12].boundary;
    uint8_t *detail = v + ed_bits[v12].detail;
    uint8_t const dwas = *detail, shift = ed_bits[v12].shift;
    uint16_t const g = tool == BRUSH_TILE         ? (uint16_t)((was & ~(tile | blight)) | ed.brush.ground)
                     : tool == BRUSH_UNBOUNDARY ? (uint16_t)(was & ~flag)
                                                : (uint16_t)(was | flag);
    if (tool == BRUSH_TILE && (was & tile) != ed.brush.ground && ed.rarity_sum)
        *detail = (uint8_t)((dwas & ~(ED_VARIATION << shift)) | Ed_Cell() << shift);
    Ed_SetGroundWord(v, g);
    return g != was || *detail != dwas;
}

/* Advanced > Reset Texture Variations (WESTRING_MENU_RESETTEXVAR): every vertex draws its ground variation anew from
 * [TerrainCellRarity], as a painted one does; its tile, flags and cliff variation stay. One terrain edit, none when
 * the data has no weights (logged when it was read) or the draw left every vertex as it was.
 * TODO: World Editor 1.29.2 is not compared for whether it draws by the same weights or leaves some vertices alone. */
void Ed_CmdResetVariations(void) {
    uint8_t *before = ed.rarity_sum ? malloc(Ed_VertBytes()) : NULL;
    size_t const detail = ed_bits[Ed_IsV12()].detail;
    uint8_t const shift = ed_bits[Ed_IsV12()].shift;
    if (!before) return;
    memcpy(before, Ed_Verts(), Ed_VertBytes());
    FOR_LOOP(y, ed.doc.w3e->height) FOR_LOOP(x, ed.doc.w3e->width) {
        uint8_t *d = Ed_Vert(Ed_Verts(), x, y) + detail;
        *d = (uint8_t)((*d & ~(ED_VARIATION << shift)) | Ed_Cell() << shift);
    }
    Ed_TerrainPush(&(edCmd_t){ .kind = CMD_TERRAIN }, before);
    Ed_Redraw();
}

/* The water level whose surface is the ground of a cliff layer, as the 1.29.2 maps' water levels all are: 0x2000 for
 * layer 2 (ground zero), 0x200 more for each layer up. */
static uint16_t Ed_LayerWater(int32_t layer) {
    return (uint16_t)MAX(0, MIN(ED_GROUND_ZERO + ED_RAW_UNIT * (layer * TILE_SIZE - HEIGHT_COR), ED_WATER_LEVEL));
}

/* The layer a cliff or water brush gives its vertices: from the one the stroke began on, within the 4 layer bits. */
static uint32_t Ed_Target(edBrush_t tool) {
    return (uint32_t)MAX(0, MIN(ed.brush.layer + ed_cliff_tools[tool - BRUSH_DEC_TWO].delta, ED_MAX_LAYER));
}

/* One vertex under a cliff or water brush: the layer the brush gives it from the one the stroke began on, the Cliff
 * Type chosen (kept on a map with no cliff types), no ramp; water also floods it under a surface at the layer pressed
 * on. True when it changed.
 * TODO: World Editor 1.29.2 is not compared for whether a cliff brush takes water away from the ground it raises, and
 * what the water brushes take as the layer pressed on where the stroke begins on water; here the vertex's layer. */
static bool Ed_Level(edBrush_t tool, uint32_t x, uint32_t y) {
    uint8_t *cliff = Ed_Vert(Ed_Verts(), x, y) + ed_bits[Ed_IsV12()].cliff;
    uint8_t const was = *cliff;
    bool changed = Ed_SetLayer(x, y, Ed_Target(tool)) | Ed_SetFlag(x, y, ed_bits[Ed_IsV12()].ramp, false);
    if (ed.brush.cliff < ARRAY_COUNT(ed.doc.w3e->cliffs)) *cliff = (uint8_t)(ed.brush.cliff << 4 | (*cliff & ED_LAYER));
    if (ed_cliff_tools[tool - BRUSH_DEC_TWO].water)
        changed |= Ed_SetFlag(x, y, ed_bits[Ed_IsV12()].water, true) | Ed_SetWater(x, y, Ed_LayerWater(ed.brush.layer));
    return changed || *cliff != was;
}

/* Ramp: where vertex (x, y) is the foot of a one-layer cliff, a layer below its neighbour on one side and level with
 * the one on the other, the three become a ramp. So is every ramp of the 1.29.2 maps: three vertices deep, the middle
 * one on the foot's layer (the renderer lifts it half a layer, W3E_RampMidpoint), and as wide as the brush was (3 to 15
 * vertices, most 5 to 8). True when a flag changed.
 * TODO: World Editor 1.29.2 is not compared for how it takes a ramp away (here a cliff brush or undo does), and for
 * a foot on two sides at a cliff's corner, which makes two ramps here. */
static bool Ed_Ramp(uint32_t x, uint32_t y) {
    static int8_t const sides[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
    uint16_t const ramp = ed_bits[Ed_IsV12()].ramp;
    uint32_t const layer = Ed_Vertex(x, y).level;
    bool changed = false;
    FOR_LOOP(k, 4) {
        int32_t const ux = (int32_t)x + sides[k][0], uy = (int32_t)y + sides[k][1];
        int32_t const dx = (int32_t)x - sides[k][0], dy = (int32_t)y - sides[k][1];
        if (!Ed_OnMap(ux, uy) || !Ed_OnMap(dx, dy) || Ed_Vertex((uint32_t)ux, (uint32_t)uy).level != layer + 1 ||
            Ed_Vertex((uint32_t)dx, (uint32_t)dy).level != layer)
            continue;
        changed |= Ed_SetFlag(x, y, ramp, true) | Ed_SetFlag((uint32_t)ux, (uint32_t)uy, ramp, true) |
                   Ed_SetFlag((uint32_t)dx, (uint32_t)dy, ramp, true);
    }
    return changed;
}

/* After a cliff or water brush gave its vertices layer to: no cell's corners more than ED_LAYER_SPAN layers apart, as
 * in every 1.29.2 map. A vertex d vertices (in rows or columns, whichever is more) from the nearest one the brush gave
 * the layer keeps its layer within d spans of it. On a map that kept the rule before, that keeps it with the least
 * change: neighbours d and d + 1 out stay within a span of each other (test_editor_cliff.c). True when one moved.
 * TODO: World Editor 1.29.2 is not compared for whether it moves the vertices around as this does, or stops the
 * brush. */
static bool Ed_Settle(edFoot_t const *f, int32_t to) {
    int32_t const reach = ED_SETTLE_REACH;
    bool changed = false;
    for (int32_t y = f->y0 - reach; y < f->y0 + f->n + reach; y++)
        for (int32_t x = f->x0 - reach; x < f->x0 + f->n + reach; x++) {
            int32_t d = INT32_MAX;
            if (!Ed_OnMap(x, y)) continue;
            FOR_LOOP(j, f->n) FOR_LOOP(i, f->n) if (Ed_Weight(f, f->x0 + (int32_t)i, f->y0 + (int32_t)j) > 0)
                d = MIN(d, MAX(abs(x - f->x0 - (int32_t)i), abs(y - f->y0 - (int32_t)j)));
            if (d == 0 || d == INT32_MAX) continue;
            int32_t const layer = (int32_t)Ed_Vertex((uint32_t)x, (uint32_t)y).level;
            int32_t const lo = to - d * ED_LAYER_SPAN, hi = to + d * ED_LAYER_SPAN;
            changed |= Ed_SetLayer((uint32_t)x, (uint32_t)y, (uint32_t)MAX(lo, MIN(layer, hi)));
        }
    return changed;
}

/* After a water brush: the dry vertices around the ones it flooded take the same water level, so the surface over a
 * shore's cells lies flat, as 96% of the 1.29.2 maps' dry vertices next to water have their water's level.
 * TODO: World Editor 1.29.2 is not compared for which vertices around a stroke take the level. */
static bool Ed_Shore(edFoot_t const *f) {
    bool changed = false;
    for (int32_t y = f->y0 - 1; y <= f->y0 + f->n; y++)
        for (int32_t x = f->x0 - 1; x <= f->x0 + f->n; x++)
            if (Ed_OnMap(x, y) && !Ed_Vertex((uint32_t)x, (uint32_t)y).water)
                changed |= Ed_SetWater((uint32_t)x, (uint32_t)y, Ed_LayerWater(ed.brush.layer));
    return changed;
}

/* Smooth's new height for the vertex at ring[1][1]: [WorldEditMisc]'s w1 times its height plus w2 times the average of
 * its neighbours on the map, heights counted from ground zero; Shift (reverse) takes the second pair. Without weights
 * in the data it stays (logged at load).
 * TODO: "all neighboring vertices" is read as the eight around it, and the heights as the vertex height alone, without
 * its cliff layer; World Editor 1.29.2 is not compared. */
static float Ed_Smooth(uint16_t (*ring)[ED_MAX_BRUSH + 2], uint32_t i, uint32_t j) {
    float const *w = ed.smooth[ed.brush.reverse], old = ring[j + 1][i + 1];
    float sum = 0;
    uint32_t n = 0;
    if (!w[0] && !w[1]) return old;
    FOR_LOOP(k, 9) if (k != 4 && ring[j + k / 3][i + k % 3] != ED_OFF_MAP) sum += ring[j + k / 3][i + k % 3], n++;
    return ED_GROUND_ZERO + w[0] * (old - ED_GROUND_ZERO) + (n ? w[1] * (sum / n - ED_GROUND_ZERO) : 0);
}

/* The vertex nearest a world point. */
static war3mapVertex_t Ed_Nearest(float x, float y) {
    w3eFile_t const *w3e = ed.doc.w3e;
    int32_t const gx = (int32_t)lroundf((x - w3e->center[0]) / TILE_SIZE);
    int32_t const gy = (int32_t)lroundf((y - w3e->center[1]) / TILE_SIZE);
    int32_t const vx = MAX(0, MIN(gx, (int32_t)w3e->width - 1)), vy = MAX(0, MIN(gy, (int32_t)w3e->height - 1));
    return Ed_Vertex((uint32_t)vx, (uint32_t)vy);
}

/* One application of a brush at a world point on the document's vertices; true when a vertex changed. Smooth averages
 * the heights as they were before this application, so the order the vertices are visited in does not count; a cliff
 * or water brush then moves the layers around it so no cell spans more than ED_LAYER_SPAN, and a water brush gives
 * the dry vertices around it its water level. */
bool Ed_BrushTick(edBrush_t tool, float x, float y) {
    edFoot_t const f = Ed_Footprint(x, y);
    uint16_t was[ED_MAX_BRUSH + 2][ED_MAX_BRUSH + 2]; /* the footprint and a ring around it, ED_OFF_MAP past the map */
    bool const level = tool >= BRUSH_DEC_TWO && tool < BRUSH_RAMP;
    bool changed = false;
    FOR_LOOP(j, f.n + 2) FOR_LOOP(i, f.n + 2) {
        int32_t const vx = f.x0 + (int32_t)i - 1, vy = f.y0 + (int32_t)j - 1;
        was[j][i] = Ed_OnMap(vx, vy) ? Ed_Height((uint32_t)vx, (uint32_t)vy) : ED_OFF_MAP;
    }
    FOR_LOOP(j, f.n) FOR_LOOP(i, f.n) {
        int32_t const vx = f.x0 + (int32_t)i, vy = f.y0 + (int32_t)j;
        float const wt = Ed_Weight(&f, vx, vy), old = was[j + 1][i + 1];
        float to = old;
        if (wt <= 0) continue;
        switch (tool) {
        case BRUSH_RAISE: to = old + ED_RAISE_STEP * wt; break;
        case BRUSH_LOWER: to = old - ED_RAISE_STEP * wt; break;
        case BRUSH_PLATEAU: to = ed.brush.level; break;
        case BRUSH_NOISE: to = old + Ed_Random() * ED_NOISE_STEP * wt; break;
        case BRUSH_SMOOTH: to = Ed_Smooth(was, i, j); break;
        case BRUSH_TILE:
        case BRUSH_BLIGHT:
        case BRUSH_BOUNDARY:
        case BRUSH_UNBOUNDARY: changed |= Ed_Paint(tool, (uint32_t)vx, (uint32_t)vy); continue;
        case BRUSH_RAMP: changed |= Ed_Ramp((uint32_t)vx, (uint32_t)vy); continue;
        default: changed |= level && Ed_Level(tool, (uint32_t)vx, (uint32_t)vy); continue;
        }
        uint16_t const nh = (uint16_t)MAX(ED_HEIGHT_MIN, MIN(lroundf(to), ED_HEIGHT_MAX));
        if (nh != was[j + 1][i + 1]) Ed_SetHeight((uint32_t)vx, (uint32_t)vy, nh), changed = true;
    }
    if (!level) return changed;
    changed |= Ed_Settle(&f, (int32_t)Ed_Target(tool));
    return ed_cliff_tools[tool - BRUSH_DEC_TWO].water ? Ed_Shore(&f) || changed : changed;
}

/* The blight mask from the vertices' flags, one cell per vertex at the map's corner, as the renderer's blight layer
 * reads a terrain mask (r_war3map_ground.c): a cell of TILE_SIZE is one vertex, and a new generation redraws it. The
 * cells of part's rectangle (the whole map's for NULL) and ED_BLIGHT_REACH around it are read again; the generation
 * is new only when blight lies there or went from there. Every edit made a new one before, and the renderer built
 * the whole map's blight again for each application of a brush that touched none. */
static void Ed_BlightMask(mapFilePart_t const *part) {
    terrainMask_t *m = &ed.doc.blight;
    uint32_t const r = ED_BLIGHT_REACH;
    uint32_t const x0 = part && part->x > r ? part->x - r : 0, y0 = part && part->y > r ? part->y - r : 0;
    uint32_t const x1 = part ? MIN(part->x + part->w + r, m->width) : m->width;
    uint32_t const y1 = part ? MIN(part->y + part->h + r, m->height) : m->height;
    bool blight = false;
    for (uint32_t y = y0; m->cells && y < y1; y++)
        for (uint32_t x = x0; x < x1; x++) {
            uint8_t *cell = &m->cells[y * m->width + x];
            blight |= *cell, blight |= *cell = Ed_Vertex(x, y).blight;
        }
    if (blight) m->generation++;
}

/* The open map's blight mask; without memory for it the map's blight is not drawn (logged). */
void Ed_TerrainOpen(void) {
    w3eFile_t const *w3e = ed.doc.w3e;
    ed.doc.blight = (terrainMask_t){ .width = w3e->width, .height = w3e->height, .cell_size = TILE_SIZE,
                                     .origin = { w3e->center[0], w3e->center[1] }, .generation = 1,
                                     .cells = calloc((size_t)w3e->width * w3e->height, 1) };
    if (!ed.doc.blight.cells) fprintf(stderr, "editor: out of memory for %s's blight; it is not drawn\n", ed.doc.path);
    Ed_BlightMask(NULL);
}

void Ed_TerrainClose(void) {
    free(ed.doc.blight.cells);
    ed.doc.blight.cells = NULL;
}

/* The renderer redraws the terrain from the file as the document has it now, and the blight from the mask: all of it
 * (part NULL), or only what stands on the vertices of part's rectangle, when nothing else changed since the renderer
 * last had the file. */
static void Ed_RedrawPart(mapFilePart_t *part) {
    uint8_t *out;
    uint32_t size;
    char err[160] = "";
    Ed_BlightMask(part);
    if (!W3_EncodeFile(W3F_W3E, ed.doc.w3e, &out, &size, err, sizeof(err))) {
        Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "war3map.w3e does not encode: %s", err);
        return;
    }
    if (part) part->data = out, part->size = size;
    if (!(part ? ed.re->UpdateMapFilePart("war3map.w3e", part) : ed.re->UpdateMapFile("war3map.w3e", out, size)))
        Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "the renderer kept the terrain it had; its message says why");
    free(out);
}

void Ed_Redraw(void) { Ed_RedrawPart(NULL); }

/* One application of the chosen brush at a world point, and the renderer told the rectangle it can have changed: the
 * footprint, with the vertices beside it for Ramp (the two a foot flags) and ED_SETTLE_REACH around it for a cliff or
 * water brush (the layers Ed_Settle moves, the shore's ring within them). */
static void Ed_BrushApply(float x, float y) {
    edBrush_t const tool = (edBrush_t)ed.brush.tool;
    edFoot_t const f = Ed_Footprint(x, y);
    int32_t const reach = tool < BRUSH_DEC_TWO ? 0 : tool < BRUSH_RAMP ? ED_SETTLE_REACH : 1;
    int32_t const x0 = MAX(0, f.x0 - reach), x1 = MIN(f.x0 + f.n + reach, (int32_t)ed.doc.w3e->width);
    int32_t const y0 = MAX(0, f.y0 - reach), y1 = MIN(f.y0 + f.n + reach, (int32_t)ed.doc.w3e->height);
    if (!Ed_BrushTick(tool, x, y) || x0 >= x1 || y0 >= y1) return;
    Ed_RedrawPart(&(mapFilePart_t){ .x = (uint32_t)x0, .y = (uint32_t)y0, .w = (uint32_t)(x1 - x0), .h = (uint32_t)(y1 - y0) });
}

/* A press with a brush: the vertices as they are, then the first application. Plateau keeps the height of the vertex
 * nearest the press for the whole stroke, the cliff and water brushes its layer. */
bool Ed_BrushBegin(float x, float y) {
    size_t const bytes = Ed_VertBytes();
    war3mapVertex_t const near = Ed_Nearest(x, y);
    free(ed.brush.before);
    if (!(ed.brush.before = malloc(bytes)))
        return Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for a terrain stroke"), false;
    memcpy(ed.brush.before, Ed_Verts(), bytes);
    ed.brush.level = near.accurate_height, ed.brush.layer = (uint8_t)near.level;
    ed.brush.rng = (ed.time * 2654435761u) | 1;
    ed.brush.at[0] = x, ed.brush.at[1] = y, ed.brush.next = ed.time + ED_BRUSH_TICK;
    ed.brush.reverse = SDL_GetModState() & KMOD_SHIFT;
    Ed_BrushApply(x, y);
    return true;
}

/* The pointer moved during a stroke: a texture or a cliff brush paints at once wherever it passes (painting again
 * where it was changes nothing), the height brushes at their tick. */
void Ed_BrushMove(float x, float y) {
    ed.brush.at[0] = x, ed.brush.at[1] = y;
    if (ed.brush.before && ed.brush.tool >= BRUSH_TILE) Ed_BrushApply(x, y);
}

/* While the button is down the brush applies once a tick where the pointer is; Shift held makes Smooth's reverse. */
void Ed_BrushFrame(void) {
    if (ed.drag != DRAG_BRUSH || !ed.brush.before || ed.time < ed.brush.next) return;
    ed.brush.next = ed.time + ED_BRUSH_TICK, ed.brush.reverse = SDL_GetModState() & KMOD_SHIFT;
    Ed_BrushApply(ed.brush.at[0], ed.brush.at[1]);
}

/* Each doodad and unit whose ground moved, its z before and after; counted into lifts when it is NULL. */
static uint32_t Ed_Lifts(uint8_t *before, edLift_t *lifts) {
    uint32_t count = 0;
    for (edLayer_t layer = LAYER_DOODADS; layer <= LAYER_UNITS; layer++) {
        edList_t const *list = Ed_List(layer);
        FOR_LOOP(i, list ? ARRAY_COUNT(list->recs) : 0) {
            float const *pos = Ed_Pos(layer, i);
            float const dz = W3_GroundZ(ed.doc.w3e, Ed_Verts(), pos) - W3_GroundZ(ed.doc.w3e, before, pos);
            if (dz == 0) continue;
            if (lifts) lifts[count] = (edLift_t){ layer, i, pos[2], pos[2] + dz };
            count++;
        }
    }
    return count;
}

/* An edit of the vertices is done; before is the vertices as it found them, which this frees. The rectangle it
 * changed, before and after, what stood on them, and the pathing cells around them become one edit (cmd's kind). A
 * Modify Tileset edit holds its tile lists (rec.terrain.sets) and the cells it rebuilds (cmd->path, the whole map),
 * and is an edit even where no vertex changed; any other that changed nothing is none. Out of memory, the edit is
 * taken back rather than kept without its undo. */
void Ed_TerrainPush(edCmd_t *cmd, uint8_t *before) {
    edTerrainCmd_t *t = &cmd->rec.terrain;
    uint8_t *verts = Ed_Verts();
    uint32_t const w = ed.doc.w3e->width, h = ed.doc.w3e->height, sz = Ed_VertSize();
    uint32_t x0 = w, y0 = h, x1 = 0, y1 = 0;
    FOR_LOOP(y, h) FOR_LOOP(x, w) if (memcmp(Ed_Vert(before, x, y), Ed_Vert(verts, x, y), sz))
        x0 = MIN(x0, x), y0 = MIN(y0, y), x1 = MAX(x1, x), y1 = MAX(y1, y);
    bool const none = x0 > x1;
    if (none && !t->sets) {
        free(before);
        return;
    }
    t->x = none ? 0 : x0, t->y = none ? 0 : y0, t->w = none ? 0 : x1 - x0 + 1, t->h = none ? 0 : y1 - y0 + 1;
    size_t const row = (size_t)t->w * sz, half = row * t->h;
    uint32_t const lifts = Ed_Lifts(before, NULL);
    t->verts = half ? malloc(2 * half) : NULL, t->lifts = lifts ? malloc(lifts * sizeof(*t->lifts)) : NULL;
    if ((half && !t->verts) || (lifts && !t->lifts)) {
        if (t->sets) Ed_SetTileset(&t->sets[0]);
        memcpy(verts, before, Ed_VertBytes());
        Ed_TerrainFree(cmd), free(before), Ed_Redraw();
        Ed_Fail(S_ERROR_SYSTEM, ed.doc.path, "out of memory for the terrain edit's undo; the edit is taken back");
        return;
    }
    FOR_LOOP(j, t->h) memcpy(t->verts + j * row, Ed_Vert(before, t->x, t->y + j), row),
                      memcpy(t->verts + half + j * row, Ed_Vert(verts, t->x, t->y + j), row);
    ARRAY_COUNT(t->lifts) = Ed_Lifts(before, t->lifts);
    FOR_EACH_ARRAY(edLift_t, l, t->lifts) Ed_Pos(l->layer, l->index)[2] = l->to;
    free(before);
    /* The pathing was left alone during the edit: the cells around the changed vertices are rebuilt once. */
    if (!cmd->path.count) cmd->path = (edPathCmd_t){ .at = { W3_VertexCells(t->x, t->y, t->w, t->h) }, .count = 1 };
    Ed_PathBegin(cmd), Ed_PathEnd(cmd);
    Ed_Push(cmd);
}

/* The stroke ends: one edit, unless it changed nothing. */
void Ed_BrushEnd(void) {
    uint8_t *before = ed.brush.before;
    ed.brush.before = NULL;
    if (before) Ed_TerrainPush(&(edCmd_t){ .kind = CMD_TERRAIN }, before);
}

/* Undo puts the tile lists, the rectangle and the lifted z back as they were, redo as the edit left them. */
void Ed_TerrainApply(edCmd_t const *cmd, bool forward) {
    edTerrainCmd_t const *t = &cmd->rec.terrain;
    size_t const row = (size_t)t->w * Ed_VertSize();
    if (t->sets) Ed_SetTileset(&t->sets[forward]);
    FOR_LOOP(j, t->h) memcpy(Ed_Vert(Ed_Verts(), t->x, t->y + j), t->verts + (forward ? row * t->h : 0) + j * row, row);
    FOR_EACH_ARRAY(edLift_t, l, t->lifts) Ed_Pos(l->layer, l->index)[2] = forward ? l->to : l->from;
    /* new tile lists redraw the whole map; any other edit changed its rectangle of vertices alone */
    if (t->sets || !t->w) Ed_Redraw();
    else Ed_RedrawPart(&(mapFilePart_t){ .x = t->x, .y = t->y, .w = t->w, .h = t->h });
}

void Ed_TerrainFree(edCmd_t *cmd) {
    edTerrainCmd_t *t = &cmd->rec.terrain;
    FOR_LOOP(i, t->sets ? 2 : 0) Ed_FreeTileset(&t->sets[i]);
    free(t->verts), free(t->lifts), free(t->sets);
    t->verts = NULL, t->lifts = NULL, t->sets = NULL;
}

/* The vertices a height brush would change where the pointer is, a mark on each. */
void Ed_DrawBrush(struct nk_command_buffer *out) {
    vec3_t hit;
    if (ed.brush.tool < 0 || (!ed.over_map && ed.drag != DRAG_BRUSH)) return;
    if (!ed.re->TraceLocation(&ed.view, ed.pointer.x, ed.pointer.y, &hit)) return;
    edFoot_t const f = Ed_Footprint(hit.x, hit.y);
    FOR_LOOP(j, f.n) FOR_LOOP(i, f.n) {
        int32_t const vx = f.x0 + (int32_t)i, vy = f.y0 + (int32_t)j;
        struct nk_vec2 p;
        if (Ed_Weight(&f, vx, vy) <= 0) continue;
        float const wx = ed.doc.w3e->center[0] + vx * (float)TILE_SIZE;
        float const wy = ed.doc.w3e->center[1] + vy * (float)TILE_SIZE;
        float const d = ED_BRUSH_DOT;
        size_t const at = (size_t)vy * ed.doc.w3e->width + (size_t)vx;
        if (!Ed_Project(wx, wy, W3_VertexZ(ed.doc.w3e, NULL, at), &p)) continue;
        nk_fill_circle(out, nk_rect(p.x - d, p.y - d, 2 * d, 2 * d), ed_brush_dot);
    }
}
