/*
 * ed_ai_terrain.c - AI backdoor commands for querying and sculpting terrain and creating new maps
 * (docs/editor/ai-bridge.md). Every terrain edit runs through Ed_TerrainPush so it becomes one undoable CMD_TERRAIN
 * edit, lifts standing doodads and units, rebuilds war3map.wpm pathing and war3map.shd shadows, and refreshes the live
 * OpenGL viewport immediately.
 */
#include "ed_ai.h"
#include "ed_agent_follow.h"
#include "ed_newmap.h"
#include "games/warcraft-3/common/terrain.h"
#include "games/warcraft-3/common/war3map_vertices.h"
#include "games/warcraft-3/common/w3_placing.h"
#include <math.h>
#include <stdlib.h>

#define ED_AI_MAX_SAMPLES 256 // vertices; hard cap per ed_terrain_query so one reply stays within bridge limits
#define ED_AI_ZERO 0x2000     // raw height of world z = 0 (DECODE_HEIGHT bias)
#define ED_AI_RAW_UNIT 4.0f   // raw height units per world unit (DECODE_HEIGHT divisor)
#define ED_AI_WATER_MASK 0x3FFF // low 14 bits of a vertex's water word (bit 14 is map-edge boundary)
#define ED_AI_LAYER_MASK 0x0F // low 4 bits of a vertex's cliff byte (0..15)
#define ED_AI_VAR_MASK 0x1F   // 5 bits of a vertex's ground variation in its detail byte
#define ED_AI_SETTLE ((ED_MAX_LAYER + ED_LAYER_SPAN - 1) / ED_LAYER_SPAN) // vertices; max settle reach around cliffs
#define ED_AI_POND 40.0f      // world units; pond's default depth: under W3_PATH_DEEP (52), so units wade through it
#define ED_AI_SEA 160.0f      // world units; sea's default depth: deep water in the middle, shallow along its shore
#define ED_AI_SHORE 16.0f     // world units; a pond's surface under its centre's ground, and how far its rim rises
                              // over that again to meet the banks: a band of wet sand, not a step

/* Terrain editing operations supported by ed_terrain. */
typedef enum {
    AT_TILE, AT_BLIGHT, AT_UNBLIGHT, AT_BOUNDARY, AT_UNBOUNDARY,
    AT_HEIGHT, AT_RAISE, AT_LOWER, AT_SMOOTH, AT_CLIFF, AT_CLIFFTYPE, AT_WATER, AT_RAMP, AT_POND, AT_COUNT
} edAiOp_t;

/* Shape and parsed arguments for one ed_terrain call. */
typedef struct {
    bool circle;
    float x0, y0, x1, y1, radius;
    int32_t vx0, vy0, vx1, vy1;
    edAiOp_t op;
    float value;
    int32_t slot, cliff_slot;
    int32_t water_mode; /* 0 dry, 1 shallow, 2 deep */
} edAiTerr_t;

static struct { cstring_t name; edAiOp_t op; } const ed_ai_ops[] = {
    { "tile", AT_TILE }, { "blight", AT_BLIGHT }, { "unblight", AT_UNBLIGHT },
    { "boundary", AT_BOUNDARY }, { "unboundary", AT_UNBOUNDARY }, { "height", AT_HEIGHT },
    { "raise", AT_RAISE }, { "lower", AT_LOWER }, { "smooth", AT_SMOOTH },
    { "cliff", AT_CLIFF }, { "clifftype", AT_CLIFFTYPE }, { "water", AT_WATER }, { "ramp", AT_RAMP },
    { "pond", AT_POND }, { "sea", AT_POND },
};

/* Vertex layout offsets and flag masks for war3map.w3e version 11 and version 12. */
static struct {
    size_t ground, detail, cliff;
    uint16_t tile, ramp, blight, water, boundary;
    uint8_t shift;
} const ed_ai_vbits[2] = {
    { offsetof(w3eVertex_t, ground), offsetof(w3eVertex_t, detail), offsetof(w3eVertex_t, cliff),
      0x0F, 0x10, 0x20, 0x40, 0x80, 0 },
    { offsetof(w3eVertex12_t, ground), offsetof(w3eVertex12_t, detail), offsetof(w3eVertex12_t, cliff),
      0x3F, 0x40, 0x80, 0x100, 0x200, 3 },
};

static bool Ed_AIV12(void) { return ed.doc.w3e->version >= 12; }

static uint16_t Ed_AIGround(uint8_t const *v) {
    size_t const at = ed_ai_vbits[Ed_AIV12()].ground;
    return (uint16_t)(v[at] | (Ed_AIV12() ? v[at + 1] << 8 : 0));
}

static void Ed_AISetGround(uint8_t *v, uint16_t g) {
    size_t const at = ed_ai_vbits[Ed_AIV12()].ground;
    v[at] = (uint8_t)g;
    if (Ed_AIV12()) v[at + 1] = (uint8_t)(g >> 8);
}

static void Ed_AISetHeight(uint32_t x, uint32_t y, uint16_t h) {
    uint8_t *v = Ed_Vert(Ed_Verts(), x, y);
    v[0] = (uint8_t)h, v[1] = (uint8_t)(h >> 8);
}

static void Ed_AISetWater(uint32_t x, uint32_t y, uint16_t level) {
    uint8_t *v = Ed_Vert(Ed_Verts(), x, y);
    uint16_t const was = (uint16_t)(v[2] | v[3] << 8), to = (uint16_t)((was & ~ED_AI_WATER_MASK) | level);
    v[2] = (uint8_t)to, v[3] = (uint8_t)(to >> 8);
}

static void Ed_AISetLayer(uint32_t x, uint32_t y, uint32_t layer) {
    uint8_t *v = Ed_Vert(Ed_Verts(), x, y), *c = v + ed_ai_vbits[Ed_AIV12()].cliff;
    if ((*c & ED_AI_LAYER_MASK) == layer) return;
    *c = (uint8_t)((*c & ~ED_AI_LAYER_MASK) | (layer & ED_AI_LAYER_MASK));
    Ed_AISetGround(v, (uint16_t)(Ed_AIGround(v) & ~ed_ai_vbits[Ed_AIV12()].ramp));
}

static void Ed_AISetFlag(uint32_t x, uint32_t y, uint16_t flag, bool on) {
    uint8_t *v = Ed_Vert(Ed_Verts(), x, y);
    uint16_t const was = Ed_AIGround(v);
    Ed_AISetGround(v, on ? (uint16_t)(was | flag) : (uint16_t)(was & ~flag));
}

static uint16_t Ed_AIWaterLevel(int32_t layer) {
    return (uint16_t)MAX(0, MIN(ED_AI_ZERO + (int32_t)ED_AI_RAW_UNIT * (layer * TILE_SIZE - HEIGHT_COR), ED_AI_WATER_MASK));
}

/* The cliff layer whose ground a water level is the surface of: Ed_AIWaterLevel back, to the nearest layer. */
static int32_t Ed_AIWaterLayer(uint16_t level) {
    float const z = ((float)(level & ED_AI_WATER_MASK) - (float)ED_AI_ZERO) / ED_AI_RAW_UNIT + HEIGHT_COR;
    return MAX(0, MIN((int32_t)lroundf(z / TILE_SIZE), ED_MAX_LAYER));
}

/* The layer a water or cliff edit counts from: the shape's centre vertex's, or for a centre already under water the
 * layer of its surface. Water painted over water so keeps its depth and surface: a river of overlapping circles took
 * the layer of a centre the circle before had lowered, dug one layer deeper with each circle under a surface a layer
 * lower, and left deep water below its banks' ground and two-layer cliffs. */
static int32_t Ed_AIBase(edAiTerr_t const *t) {
    war3mapVertex_t const mid = Ed_Vertex((uint32_t)((t->vx0 + t->vx1) / 2), (uint32_t)((t->vy0 + t->vy1) / 2));
    return mid.water ? Ed_AIWaterLayer(mid.waterlevel) : (int32_t)mid.level;
}

/* A vertex's ground in world units, as the game draws it and pathing measures water from (W3_Depth). */
static float Ed_AIGroundZ(war3mapVertex_t const *v) {
    return ((float)v->accurate_height - (float)ED_AI_ZERO) / ED_AI_RAW_UNIT + (float)v->level * TILE_SIZE - HEIGHT_COR;
}

/* How far a vertex lies from the shape's middle to its rim, 0 to 1; above 1 outside. A rectangle's is its nearer
 * side's, so a pond in one is a basin with straight shores. */
static float Ed_AIShapeU(edAiTerr_t const *t, int32_t vx, int32_t vy) {
    float const wx = ed.doc.w3e->center[0] + (float)vx * TILE_SIZE;
    float const wy = ed.doc.w3e->center[1] + (float)vy * TILE_SIZE;
    if (t->circle) return t->radius > 0 ? hypotf(wx - t->x0, wy - t->y0) / t->radius : 2.0f;
    float const hw = (t->x1 - t->x0) / 2, hh = (t->y1 - t->y0) / 2;
    if (hw <= 0 || hh <= 0) return 2.0f;
    return MAX(fabsf(wx - (t->x0 + hw)) / hw, fabsf(wy - (t->y0 + hh)) / hh);
}

/* pond and sea: a basin dug into the ground under one flat surface, the cliff layers as they are. water lowers whole
 * layers, so its every shore was a cliff face, a block a tile wide; here the ground falls smoothly from the banks to
 * t->value under the surface and the shore is wherever it comes up through the water, as the ponds of the 1.29.2
 * maps lie. The surface is ED_AI_SHORE under the centre's ground, or a centre's water already there, so overlapping
 * shapes make one pond of any outline; ground already lower stays. Vertices up to ED_AI_SHORE over the surface are
 * wet too, so the water reaches the shore it laps, and take the bed's tile when one is given (sand, dirt: grass seen
 * through clear water reads as a flooded meadow). */
static void Ed_AIPond(edAiTerr_t const *t) {
    float const slk = W3_TilesetWater(Ed_PathTables(), (char)ed.doc.w3e->tileset, NULL);
    war3mapVertex_t const mid = Ed_Vertex((uint32_t)((t->vx0 + t->vx1) / 2), (uint32_t)((t->vy0 + t->vy1) / 2));
    float const zs = mid.water ? W3_WaterSurfaceHeight(mid.waterlevel, slk) : Ed_AIGroundZ(&mid) - ED_AI_SHORE;
    long const raw = lroundf(ED_AI_ZERO + ED_AI_RAW_UNIT * (zs - slk * TILE_SIZE));
    uint16_t const wl = (uint16_t)MAX(0, MIN(raw, ED_AI_WATER_MASK));
    uint16_t const flag = ed_ai_vbits[Ed_AIV12()].water;
    for (int32_t vy = MAX(0, t->vy0 - 1); vy <= MIN((int32_t)ed.doc.w3e->height - 1, t->vy1 + 1); vy++)
        for (int32_t vx = MAX(0, t->vx0 - 1); vx <= MIN((int32_t)ed.doc.w3e->width - 1, t->vx1 + 1); vx++) {
            uint32_t const ux = (uint32_t)vx, uy = (uint32_t)vy;
            float const u = Ed_AIShapeU(t, vx, vy), u2 = u * u;
            war3mapVertex_t const v = Ed_Vertex(ux, uy);
            if (u >= 1) { /* the ring around: the surface's level for the shore cells it closes, wet or not */
                if (!v.water) Ed_AISetWater(ux, uy, wl);
                continue;
            }
            float const z = MIN(Ed_AIGroundZ(&v), zs - t->value * (1 - u2) + 2 * ED_AI_SHORE * u2 * u2);
            long const h = lroundf(ED_AI_ZERO + ED_AI_RAW_UNIT * (z - (float)v.level * TILE_SIZE + HEIGHT_COR));
            Ed_AISetHeight(ux, uy, (uint16_t)MAX(ED_HEIGHT_MIN, MIN(h, ED_HEIGHT_MAX)));
            if (z >= zs + ED_AI_SHORE) continue;
            Ed_AISetFlag(ux, uy, flag, true), Ed_AISetWater(ux, uy, wl);
            if (t->slot >= 0) Ed_SetTile(ux, uy, (uint32_t)t->slot); /* the bed, and the wet band of its shore */
        }
}

static uint8_t Ed_AICell(void) {
    if (!ed.rarity_sum) return 0;
    uint32_t pick = W3_Rand(&ed.brush.rng) % ed.rarity_sum;
    uint8_t id = 0;
    while (pick >= ed.rarity[id]) pick -= ed.rarity[id++];
    return id;
}

static int32_t Ed_AIClampVX(float wx) {
    int32_t const gx = (int32_t)lroundf((wx - ed.doc.w3e->center[0]) / TILE_SIZE);
    return MAX(0, MIN(gx, (int32_t)ed.doc.w3e->width - 1));
}

static int32_t Ed_AIClampVY(float wy) {
    int32_t const gy = (int32_t)lroundf((wy - ed.doc.w3e->center[1]) / TILE_SIZE);
    return MAX(0, MIN(gy, (int32_t)ed.doc.w3e->height - 1));
}

/* Weight of vertex (vx, vy) inside the parsed circle or rectangle; 0 outside. */
static float Ed_AIShapeWeight(edAiTerr_t const *t, int32_t vx, int32_t vy) {
    float const wx = ed.doc.w3e->center[0] + (float)vx * TILE_SIZE;
    float const wy = ed.doc.w3e->center[1] + (float)vy * TILE_SIZE;
    if (!t->circle) return wx >= t->x0 && wx <= t->x1 && wy >= t->y0 && wy <= t->y1 ? 1.0f : 0.0f;
    float const d = hypotf(wx - t->x0, wy - t->y0);
    if (d > t->radius) return 0.0f;
    float const u = t->radius > 0 ? d / t->radius : 0.0f;
    return 1.0f - u * u;
}

/* Resolve a tile or cliff 4CC (or numeric slot index) against the open map's w3e list; -1 if not found. */
static int32_t Ed_AIFindSlot(uint32_t const *ids, uint32_t count, cstring_t arg) {
    uint32_t id = 0;
    int32_t slot = -1;
    if (Ed_AIId(arg, &id)) {
        FOR_LOOP(i, count) if (ids[i] == id) return (int32_t)i;
        return -1;
    }
    return Ed_AIInt(arg, &slot) && slot >= 0 && (uint32_t)slot < count ? slot : -1;
}

/* Argument i as a cliff type of the open map's tileset into t->cliff_slot; false, replying the error, if it is not. */
static bool Ed_AICliff(edAiTerr_t *t, int i) {
    t->cliff_slot = Ed_AIFindSlot(ed.doc.w3e->cliffs, ARRAY_COUNT(ed.doc.w3e->cliffs), ed.ei.Argv(i));
    if (t->cliff_slot < 0) return Ed_ReplyError("ed_terrain: cliff %s is not in this map's tileset", ed.ei.Argv(i)), false;
    return true;
}

/* ed_terrain_query <x0> <y0> <x1> <y1> [step]: inspect terrain vertices in a world box. */
static void Ed_TerrainQuery_f(void) {
    float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
    int32_t step = 1;
    int const argc = ed.ei.Argc();
    if (!Ed_AINeedMap("ed_terrain_query")) return;
    if (argc < 5 || argc > 6 || !Ed_AIFloat(ed.ei.Argv(1), &x0) || !Ed_AIFloat(ed.ei.Argv(2), &y0) ||
        !Ed_AIFloat(ed.ei.Argv(3), &x1) || !Ed_AIFloat(ed.ei.Argv(4), &y1) ||
        (argc == 6 && (!Ed_AIInt(ed.ei.Argv(5), &step) || step < 1)))
        return Ed_ReplyError("usage: ed_terrain_query <x0> <y0> <x1> <y1> [step]");
    w3eFile_t const *w3e = ed.doc.w3e;
    int32_t const vx0 = Ed_AIClampVX(MIN(x0, x1)), vx1 = Ed_AIClampVX(MAX(x0, x1));
    int32_t const vy0 = Ed_AIClampVY(MIN(y0, y1)), vy1 = Ed_AIClampVY(MAX(y0, y1));
    int32_t const cols = vx1 - vx0 + 1, rows = vy1 - vy0 + 1;
    while (((cols + step - 1) / step) * ((rows + step - 1) / step) > ED_AI_MAX_SAMPLES) step++;
    Ed_Reply("terrain_query vx=%d..%d vy=%d..%d step=%d", vx0, vx1, vy0, vy1, step);
    for (int32_t vy = vy0; vy <= vy1; vy += step) {
        for (int32_t vx = vx0; vx <= vx1; vx += step) {
            war3mapVertex_t const v = Ed_Vertex((uint32_t)vx, (uint32_t)vy);
            char tid[5] = "none", cid[5] = "none", fl[40] = "";
            if (v.ground < ARRAY_COUNT(w3e->grounds)) Ed_AIIdStr(w3e->grounds[v.ground], tid);
            if (v.cliff < ARRAY_COUNT(w3e->cliffs)) Ed_AIIdStr(w3e->cliffs[v.cliff], cid);
            snprintf(fl, sizeof(fl), "%s%s%s%s", v.water ? "W" : "", v.blight ? "B" : "", v.ramp ? "R" : "",
                     v.boundary ? "X" : "");
            float const wx = w3e->center[0] + (float)vx * TILE_SIZE, wy = w3e->center[1] + (float)vy * TILE_SIZE;
            float const z = ((float)v.accurate_height - (float)ED_AI_ZERO) / ED_AI_RAW_UNIT +
                            (float)((int32_t)v.level - 2) * TILE_SIZE;
            Ed_Reply("vertex %d,%d world=%g,%g h=%u z=%.1f layer=%u tile=%s cliff=%s flags=%s", vx, vy, wx, wy,
                     v.accurate_height, z, v.level, tid, cid, fl[0] ? fl : "-");
        }
    }
}

/* Settle cliff layers around a modified area so no cell spans more than ED_LAYER_SPAN layers. */
static void Ed_AISettle(edAiTerr_t const *t, int32_t target) {
    w3eFile_t const *w3e = ed.doc.w3e;
    int32_t const rx0 = MAX(0, t->vx0 - ED_AI_SETTLE), rx1 = MIN((int32_t)w3e->width - 1, t->vx1 + ED_AI_SETTLE);
    int32_t const ry0 = MAX(0, t->vy0 - ED_AI_SETTLE), ry1 = MIN((int32_t)w3e->height - 1, t->vy1 + ED_AI_SETTLE);
    for (int32_t y = ry0; y <= ry1; y++) {
        for (int32_t x = rx0; x <= rx1; x++) {
            if (Ed_AIShapeWeight(t, x, y) > 0) continue;
            int32_t d = INT32_MAX;
            for (int32_t sy = t->vy0; sy <= t->vy1; sy++)
                for (int32_t sx = t->vx0; sx <= t->vx1; sx++)
                    if (Ed_AIShapeWeight(t, sx, sy) > 0) d = MIN(d, MAX(abs(x - sx), abs(y - sy)));
            if (d == INT32_MAX) continue;
            int32_t const cur = (int32_t)Ed_Vertex((uint32_t)x, (uint32_t)y).level;
            int32_t const lo = target - d * ED_LAYER_SPAN, hi = target + d * ED_LAYER_SPAN;
            Ed_AISetLayer((uint32_t)x, (uint32_t)y, (uint32_t)MAX(0, MIN(ED_MAX_LAYER, MAX(lo, MIN(cur, hi)))));
        }
    }
}

/* Parse shape, bounds, operation and arguments for ed_terrain; false replies with usage/error. */
static bool Ed_AIParseTerrain(edAiTerr_t *t) {
    int const argc = ed.ei.Argc();
    memset(t, 0, sizeof(*t));
    t->cliff_slot = -1;
    if (argc < 6) return false;
    cstring_t const shape = ed.ei.Argv(1);
    int op_i = 0;
    if (!strcasecmp(shape, "circle") && argc >= 6) {
        t->circle = true, op_i = 5;
        if (!Ed_AIFloat(ed.ei.Argv(2), &t->x0) || !Ed_AIFloat(ed.ei.Argv(3), &t->y0) ||
            !Ed_AIFloat(ed.ei.Argv(4), &t->radius) || t->radius < 0)
            return false;
        t->vx0 = Ed_AIClampVX(t->x0 - t->radius), t->vx1 = Ed_AIClampVX(t->x0 + t->radius);
        t->vy0 = Ed_AIClampVY(t->y0 - t->radius), t->vy1 = Ed_AIClampVY(t->y0 + t->radius);
    } else if (!strcasecmp(shape, "rect") && argc >= 7) {
        float a0, a1, b0, b1;
        op_i = 6;
        if (!Ed_AIFloat(ed.ei.Argv(2), &a0) || !Ed_AIFloat(ed.ei.Argv(3), &a1) ||
            !Ed_AIFloat(ed.ei.Argv(4), &b0) || !Ed_AIFloat(ed.ei.Argv(5), &b1))
            return false;
        t->x0 = MIN(a0, b0), t->x1 = MAX(a0, b0), t->y0 = MIN(a1, b1), t->y1 = MAX(a1, b1);
        t->vx0 = Ed_AIClampVX(t->x0), t->vx1 = Ed_AIClampVX(t->x1);
        t->vy0 = Ed_AIClampVY(t->y0), t->vy1 = Ed_AIClampVY(t->y1);
    } else return false;
    bool found = false;
    FOR_LOOP(i, sizeof(ed_ai_ops) / sizeof(*ed_ai_ops))
        if (!strcasecmp(ed.ei.Argv(op_i), ed_ai_ops[i].name)) t->op = ed_ai_ops[i].op, found = true;
    if (!found) return false;
    int const arg_i = op_i + 1;
    if (t->op == AT_TILE) {
        if (argc <= arg_i) return false;
        t->slot = Ed_AIFindSlot(ed.doc.w3e->grounds, ARRAY_COUNT(ed.doc.w3e->grounds), ed.ei.Argv(arg_i));
        if (t->slot < 0) return Ed_ReplyError("ed_terrain: tile %s is not in this map's tileset", ed.ei.Argv(arg_i)), false;
    } else if (t->op == AT_HEIGHT || t->op == AT_RAISE || t->op == AT_LOWER) {
        if (argc <= arg_i || !Ed_AIFloat(ed.ei.Argv(arg_i), &t->value)) return false;
    } else if (t->op == AT_CLIFF) {
        if (argc <= arg_i || !Ed_AIInt(ed.ei.Argv(arg_i), &t->slot) || t->slot < 0 || t->slot > ED_MAX_LAYER) return false;
        if (argc > arg_i + 1 && !Ed_AICliff(t, arg_i + 1)) return false;
    } else if (t->op == AT_CLIFFTYPE) { /* the type alone: cliff sets it only with one layer for the whole shape */
        if (argc <= arg_i || !Ed_AICliff(t, arg_i)) return false;
    } else if (t->op == AT_POND) {
        int tile_i = arg_i; /* [depth] [bed tile], either left out */
        t->value = !strcasecmp(ed.ei.Argv(op_i), "sea") ? ED_AI_SEA : ED_AI_POND, t->slot = -1;
        if (argc > arg_i && Ed_AIFloat(ed.ei.Argv(arg_i), &t->value)) {
            if (t->value <= 0) return false;
            tile_i++;
        }
        if (argc > tile_i + 1) return false;
        if (argc > tile_i && (t->slot = Ed_AIFindSlot(ed.doc.w3e->grounds, ARRAY_COUNT(ed.doc.w3e->grounds), ed.ei.Argv(tile_i))) < 0)
            return Ed_ReplyError("ed_terrain: tile %s is not in this map's tileset", ed.ei.Argv(tile_i)), false;
    } else if (t->op == AT_WATER) {
        if (argc <= arg_i) return false;
        cstring_t const wm = ed.ei.Argv(arg_i);
        if (!strcasecmp(wm, "dry")) t->water_mode = 0;
        else if (!strcasecmp(wm, "shallow")) t->water_mode = 1;
        else if (!strcasecmp(wm, "deep")) t->water_mode = 2;
        else return false;
        if (argc > arg_i + 1 && !Ed_AICliff(t, arg_i + 1)) return false;
    }
    return true;
}

/* Apply parsed terrain operation to vertices in place; before holds the pre-edit snapshot for Smooth. */
static void Ed_AIApplyTerrain(edAiTerr_t const *t, uint8_t const *before) {
    bool const v12 = Ed_AIV12();
    uint32_t const w = ed.doc.w3e->width, h = ed.doc.w3e->height;
    int32_t const base = Ed_AIBase(t);
    int32_t const wtarget = MAX(0, base - t->water_mode);
    uint16_t const wlevel = Ed_AIWaterLevel(base);
    if (t->op == AT_POND) return Ed_AIPond(t);
    if (!ed.brush.rng) ed.brush.rng = (ed.time * 2654435761u) | 1;
    for (int32_t vy = t->vy0; vy <= t->vy1; vy++) {
        for (int32_t vx = t->vx0; vx <= t->vx1; vx++) {
            float const wt = Ed_AIShapeWeight(t, vx, vy);
            if (wt <= 0) continue;
            uint32_t const ux = (uint32_t)vx, uy = (uint32_t)vy;
            if (t->op == AT_TILE) {
                uint8_t *v = Ed_Vert(Ed_Verts(), ux, uy), *d = v + ed_ai_vbits[v12].detail;
                uint8_t const sh = ed_ai_vbits[v12].shift;
                Ed_SetTile(ux, uy, (uint32_t)t->slot);
                Ed_AISetFlag(ux, uy, ed_ai_vbits[v12].blight, false);
                if (ed.rarity_sum) *d = (uint8_t)((*d & ~(ED_AI_VAR_MASK << sh)) | Ed_AICell() << sh);
            } else if (t->op == AT_BLIGHT || t->op == AT_UNBLIGHT)
                Ed_AISetFlag(ux, uy, ed_ai_vbits[v12].blight, t->op == AT_BLIGHT);
            else if (t->op == AT_BOUNDARY || t->op == AT_UNBOUNDARY)
                Ed_AISetFlag(ux, uy, ed_ai_vbits[v12].boundary, t->op == AT_BOUNDARY);
            else if (t->op == AT_HEIGHT)
                Ed_AISetHeight(ux, uy, (uint16_t)MAX(ED_HEIGHT_MIN, MIN(lroundf(ED_AI_ZERO + t->value * ED_AI_RAW_UNIT), ED_HEIGHT_MAX)));
            else if (t->op == AT_RAISE || t->op == AT_LOWER) {
                float const sgn = t->op == AT_RAISE ? 1.0f : -1.0f;
                float const nh = (float)Ed_Height(ux, uy) + sgn * t->value * ED_AI_RAW_UNIT * wt;
                Ed_AISetHeight(ux, uy, (uint16_t)MAX(ED_HEIGHT_MIN, MIN(lroundf(nh), ED_HEIGHT_MAX)));
            } else if (t->op == AT_SMOOTH) {
                float const *sw = ed.smooth[0];
                float sum = 0, old = 0;
                uint32_t n = 0;
                uint8_t const *ov = Ed_Vert((uint8_t *)before, ux, uy);
                old = (float)(uint16_t)(ov[0] | ov[1] << 8);
                for (int32_t dy = -1; dy <= 1; dy++) for (int32_t dx = -1; dx <= 1; dx++) {
                    if ((!dx && !dy) || vx + dx < 0 || vy + dy < 0 || vx + dx >= (int32_t)w || vy + dy >= (int32_t)h) continue;
                    uint8_t const *nv = Ed_Vert((uint8_t *)before, (uint32_t)(vx + dx), (uint32_t)(vy + dy));
                    sum += (float)(uint16_t)(nv[0] | nv[1] << 8), n++;
                }
                float const to = (sw[0] || sw[1]) ? ED_AI_ZERO + sw[0] * (old - ED_AI_ZERO) + (n ? sw[1] * (sum / n - ED_AI_ZERO) : 0) : (n ? (old + sum / n) * 0.5f : old);
                Ed_AISetHeight(ux, uy, (uint16_t)MAX(ED_HEIGHT_MIN, MIN(lroundf(to), ED_HEIGHT_MAX)));
            } else if (t->op == AT_CLIFF) {
                Ed_AISetLayer(ux, uy, (uint32_t)t->slot);
                if (t->cliff_slot >= 0) Ed_SetCliffType(ux, uy, (uint32_t)t->cliff_slot);
            } else if (t->op == AT_CLIFFTYPE)
                Ed_SetCliffType(ux, uy, (uint32_t)t->cliff_slot);
            else if (t->op == AT_WATER) {
                if (!t->water_mode) Ed_AISetFlag(ux, uy, ed_ai_vbits[v12].water, false);
                else {
                    Ed_AISetLayer(ux, uy, (uint32_t)wtarget);
                    if (t->cliff_slot >= 0) Ed_SetCliffType(ux, uy, (uint32_t)t->cliff_slot);
                    Ed_AISetFlag(ux, uy, ed_ai_vbits[v12].water, true);
                    Ed_AISetWater(ux, uy, wlevel);
                }
            } else if (t->op == AT_RAMP) {
                static int8_t const dirs[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
                uint32_t const lv = Ed_Vertex(ux, uy).level;
                FOR_LOOP(k, 4) {
                    int32_t const ax = vx + dirs[k][0], ay = vy + dirs[k][1], bx = vx - dirs[k][0], by = vy - dirs[k][1];
                    if (ax < 0 || ay < 0 || bx < 0 || by < 0 || ax >= (int32_t)w || ay >= (int32_t)h ||
                        bx >= (int32_t)w || by >= (int32_t)h) continue;
                    if (Ed_Vertex((uint32_t)ax, (uint32_t)ay).level == lv + 1 && Ed_Vertex((uint32_t)bx, (uint32_t)by).level == lv)
                        Ed_AISetFlag(ux, uy, ed_ai_vbits[v12].ramp, true),
                        Ed_AISetFlag((uint32_t)ax, (uint32_t)ay, ed_ai_vbits[v12].ramp, true),
                        Ed_AISetFlag((uint32_t)bx, (uint32_t)by, ed_ai_vbits[v12].ramp, true);
                }
            }
        }
    }
    if (t->op == AT_CLIFF) Ed_AISettle(t, t->slot);
    if (t->op == AT_WATER && t->water_mode) {
        Ed_AISettle(t, wtarget);
        for (int32_t y = MAX(0, t->vy0 - 1); y <= MIN((int32_t)h - 1, t->vy1 + 1); y++)
            for (int32_t x = MAX(0, t->vx0 - 1); x <= MIN((int32_t)w - 1, t->vx1 + 1); x++)
                if (!Ed_Vertex((uint32_t)x, (uint32_t)y).water) Ed_AISetWater((uint32_t)x, (uint32_t)y, wlevel);
    }
}

/* ed_terrain <circle cx cy r | rect x0 y0 x1 y1> <op> [arg...]: one undoable CMD_TERRAIN edit. */
static void Ed_Terrain_f(void) {
    edAiTerr_t t;
    if (!Ed_AINeedMap("ed_terrain")) return;
    if (!Ed_AIParseTerrain(&t)) {
        if (!ed.status[0])
            Ed_ReplyError("usage: ed_terrain <circle cx cy r | rect x0 y0 x1 y1> <tile|blight|unblight|boundary|unboundary|height|raise|lower|smooth|cliff|clifftype|water|ramp|pond|sea> [arg]");
        return;
    }
    if (Ed_FollowPoint(t.circle ? t.x0 : (t.x0 + t.x1) / 2, t.circle ? t.y0 : (t.y0 + t.y1) / 2)) return;
    size_t const bytes = Ed_VertBytes();
    uint8_t *before = malloc(bytes);
    if (!before) return Ed_ReplyError("ed_terrain: out of memory");
    memcpy(before, Ed_Verts(), bytes);
    Ed_AIApplyTerrain(&t, before);
    uint32_t changed = 0, sz = Ed_VertSize();
    FOR_LOOP(y, ed.doc.w3e->height) FOR_LOOP(x, ed.doc.w3e->width)
        if (memcmp(Ed_Vert(before, x, y), Ed_Vert(Ed_Verts(), x, y), sz)) changed++;
    Ed_TerrainPush(&(edCmd_t){ .kind = CMD_TERRAIN }, before);
    if (changed) Ed_Redraw();
    Ed_Reply("terrain changed=%u history=%u/%u", changed, ed.doc.done, ed.doc.count);
}

/* ed_newmap <w> <h> <tileset> [layer] [none|shallow|deep]: create and open a new map programmatically. */
static void Ed_NewMap_f(void) {
    int32_t w = 0, h = 0, layer = 2;
    w3Water_t water = W3_WATER_NONE;
    int const argc = ed.ei.Argc();
    if (argc < 4 || argc > 6 || !Ed_AIInt(ed.ei.Argv(1), &w) || !Ed_AIInt(ed.ei.Argv(2), &h) ||
        strlen(ed.ei.Argv(3)) != 1 || (argc >= 5 && !Ed_AIInt(ed.ei.Argv(4), &layer)))
        return Ed_ReplyError("usage: ed_newmap <w> <h> <tileset_char> [layer] [none|shallow|deep]");
    if (argc == 6) {
        cstring_t const wm = ed.ei.Argv(5);
        if (!strcasecmp(wm, "shallow")) water = W3_WATER_SHALLOW;
        else if (!strcasecmp(wm, "deep")) water = W3_WATER_DEEP;
        else if (strcasecmp(wm, "none")) return Ed_ReplyError("ed_newmap: water must be none, shallow or deep");
    }
    if (!Ed_NewMapCreate((uint32_t)w, (uint32_t)h, (uint8_t)ed.ei.Argv(3)[0], (uint32_t)layer, water))
        return Ed_ReplyError("ed_newmap: invalid size/tileset or creation failed (%s)", ed.status);
    Ed_Reply("newmap size=%dx%d tileset=%c map=\"%s\"", w, h, ed.ei.Argv(3)[0], ed.doc.path);
}

static struct { cstring_t name; void (*func)(void); } const ed_ai_terrain_cmds[] = {
    { "ed_terrain_query", Ed_TerrainQuery_f },
    { "ed_terrain", Ed_Terrain_f },
    { "ed_newmap", Ed_NewMap_f },
};

void Ed_AITerrainInit(void) {
    FOR_LOOP(i, sizeof(ed_ai_terrain_cmds) / sizeof(*ed_ai_terrain_cmds))
        ed.ei.AddCommand(ed_ai_terrain_cmds[i].name, ed_ai_terrain_cmds[i].func);
}

void Ed_AITerrainShutdown(void) {
    FOR_LOOP(i, sizeof(ed_ai_terrain_cmds) / sizeof(*ed_ai_terrain_cmds))
        ed.ei.RemoveCommand(ed_ai_terrain_cmds[i].name);
}
