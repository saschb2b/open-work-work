/*
 * test_shadows.c - war3map.shd as World Editor 1.29.2 bakes it (games/warcraft-3/common/w3_shadow.c,
 * docs/editor.md#shadows), on a terrain built here: 9 by 9 vertices, 8 by 8 tiles, 32 by 32 cells, its south-west
 * corner at the world's origin, flat ground at height zero on layer 2. The sun is ts_light, not the stock (0.3, 0.3,
 * -0.25), and the models are the test's own: a box doodad TS_BOX wide and TS_BOX_TOP high that its table scale
 * TS_SCALE doubles, and a cliff model that is its tile's quad a layer up, so no rule can pass on a retail constant.
 */
#include <stdlib.h>
#include <string.h>

#include "games/warcraft-3/common/w3_shadow.h"
#include "test.h"

#define TS_SIDE 9          // vertices per side of the test terrain
#define TS_CELLS 32        // cells per side: (TS_SIDE - 1) * W3_PATH_SCALE
#define TS_UNSET 0x01      // a cell value no bake writes: a cell still holding it was not baked
#define TS_BOX 32.0f       // world units; the box model's side before TS_SCALE
#define TS_BOX_TOP 64.0f   // world units; the box model's height before TS_SCALE
#define TS_SCALE 2.0f      // the box's table scale (Doodads.slk defScale), no stock 1
#define TS_MDX 1024        // bytes; room for the test's MDX files
#define TS_ASKED 64        // cliff models a test records: one per tile of the 8 by 8, as the ramp test may ask
#define TS_CLIFF_ID MAKEFOURCC('C', 'T', 's', 't') // the terrain's one cliff type, in no retail CliffTypes.slk

/* The test map: terrain, cells, doodads, the models and the shadows' input over them. */
typedef struct {
    w3eVertex_t verts[TS_SIDE * TS_SIDE];
    uint32_t grounds[1], cliffs[1];
    w3eFile_t w3e;
    uint8_t cells[TS_CELLS * TS_CELLS];
    dooDoodad_t placed[2];
    dooFile_t doo;
    w3Shadows_t in;
    vec3_t box_verts[8], cliff_verts[4];
    uint32_t box_corners[36], cliff_corners[6];
    w3Mesh_t box, cliff;
    char cfgs[TS_ASKED][5]; /* the cliff configurations asked for, in order */
    uint32_t variations[TS_ASKED], types[TS_ASKED], asked;
    bool ramps[TS_ASKED]; /* asked for from the ramp transitions */
} tsMap_t;

static tsMap_t ts;
static vec3_t const ts_light = { 0.5f, 0.25f, -0.5f }; /* shadows fall 1 unit east and 0.5 north per unit down */

static w3Mesh_t const *TS_Cliff(uint32_t type, char const cfg[5], uint32_t variation, bool ramp, void *user) {
    (void)user;
    if (ts.asked < TS_ASKED)
        memcpy(ts.cfgs[ts.asked], cfg, 5), ts.variations[ts.asked] = variation, ts.types[ts.asked] = type,
        ts.ramps[ts.asked] = ramp;
    ts.asked++;
    return &ts.cliff;
}

static w3Mesh_t const *TS_Caster(dooDoodad_t const *d, float *scale, void *user) {
    (void)user;
    *scale = TS_SCALE;
    return d->id == MAKEFOURCC('X', 'B', 'o', 'x') ? &ts.box : NULL;
}

/* A box's eight corners (bit 0 x, bit 1 y, bit 2 z) and its six faces as twelve triangles. */
static void TS_Box(vec3_t lo, vec3_t hi, vec3_t *verts, uint32_t *corners) {
    static uint8_t const quads[6][4] = { { 0, 1, 3, 2 }, { 4, 6, 7, 5 }, { 0, 4, 5, 1 },
                                         { 2, 3, 7, 6 }, { 0, 2, 6, 4 }, { 1, 5, 7, 3 } };
    FOR_LOOP(i, 8) verts[i] = (vec3_t){ i & 1 ? hi.x : lo.x, i & 2 ? hi.y : lo.y, i & 4 ? hi.z : lo.z };
    FOR_LOOP(q, 6) {
        uint8_t const *f = quads[q];
        uint32_t const t[6] = { f[0], f[1], f[2], f[0], f[2], f[3] };
        memcpy(corners + 6 * q, t, sizeof(t));
    }
}

/* Flat ground at zero on layer 2, cliff type 0 named TS_CLIFF_ID, every cell TS_UNSET, no doodads. The cliff model is
 * its tile's quad a layer up in the game's model space (x from -128 at the north to 0, y from 0 at the west). */
static void TS_Begin(void) {
    memset(&ts, 0, sizeof(ts));
    FOR_LOOP(i, TS_SIDE * TS_SIDE) ts.verts[i] = (w3eVertex_t){ .height = 0x2000, .cliff = 2 };
    ts.w3e = (w3eFile_t){ .version = 11, .tileset = 'L', .width = TS_SIDE, .height = TS_SIDE };
    ts.grounds[0] = MAKEFOURCC('L', 'd', 'r', 't'), ts.cliffs[0] = TS_CLIFF_ID;
    ts.w3e.grounds = ts.grounds, ARRAY_COUNT(ts.w3e.grounds) = 1;
    ts.w3e.cliffs = ts.cliffs, ARRAY_COUNT(ts.w3e.cliffs) = 1;
    ts.w3e.verts = ts.verts, ARRAY_COUNT(ts.w3e.verts) = TS_SIDE * TS_SIDE;
    ts.doo.doodads = ts.placed;
    TS_Box((vec3_t){ -TS_BOX / 2, -TS_BOX / 2, 0 }, (vec3_t){ TS_BOX / 2, TS_BOX / 2, TS_BOX_TOP }, ts.box_verts,
           ts.box_corners);
    ts.box = (w3Mesh_t){ .mins = { -TS_BOX / 2, -TS_BOX / 2, 0 }, .maxs = { TS_BOX / 2, TS_BOX / 2, TS_BOX_TOP } };
    ts.box.verts = ts.box_verts, ARRAY_COUNT(ts.box.verts) = 8;
    ts.box.corners = ts.box_corners, ARRAY_COUNT(ts.box.corners) = 36;
    ts.cliff_verts[0] = (vec3_t){ -128, 0, 128 }, ts.cliff_verts[1] = (vec3_t){ -128, 128, 128 };
    ts.cliff_verts[2] = (vec3_t){ 0, 128, 128 }, ts.cliff_verts[3] = (vec3_t){ 0, 0, 128 };
    uint32_t const quad[6] = { 0, 1, 2, 0, 2, 3 };
    memcpy(ts.cliff_corners, quad, sizeof(quad));
    ts.cliff = (w3Mesh_t){ .mins = { -128, 0, 128 }, .maxs = { 0, 128, 128 } };
    ts.cliff.verts = ts.cliff_verts, ARRAY_COUNT(ts.cliff.verts) = 4;
    ts.cliff.corners = ts.cliff_corners, ARRAY_COUNT(ts.cliff.corners) = 6;
    ts.in = (w3Shadows_t){ .w3e = &ts.w3e, .doo = &ts.doo, .light = ts_light, .cliff = TS_Cliff, .caster = TS_Caster };
    memset(ts.cells, TS_UNSET, sizeof(ts.cells));
}

static w3eVertex_t *TS_V(uint32_t x, uint32_t y) { return &ts.verts[y * TS_SIDE + x]; }
static uint8_t TS_Cell(uint32_t x, uint32_t y) { return ts.cells[y * TS_CELLS + x]; }
static bool TS_Bake(w3CellRect_t r) { return W3_BuildShadows(&ts.in, ts.cells, r); }
static void TS_BakeAll(void) { T_ASSERT(TS_Bake((w3CellRect_t){ 0, 0, TS_CELLS, TS_CELLS })); }

static uint32_t TS_Dark(void) {
    uint32_t n = 0;
    FOR_LOOP(i, TS_CELLS * TS_CELLS) n += ts.cells[i] == W3_SHADOW_DARK;
    return n;
}

/* A doodad of id at x, y world units, on the ground, unturned and unscaled. */
static void TS_Place(uint32_t i, uint32_t id, float x, float y) {
    ts.placed[i] = (dooDoodad_t){ .id = id, .pos = { x, y, 0 }, .scale = { 1, 1, 1 } };
    ARRAY_COUNT(ts.doo.doodads) = MAX(ARRAY_COUNT(ts.doo.doodads), i + 1);
}

/* Vertex (4, 4) a layer up: the four tiles around it are cliffs. */
static void TS_Raise(void) { TS_V(4, 4)->cliff = 3; }

/* An MDX file: MDLX, a VERS, and a GEOS of two geosets, a triangle list with every chunk a retail geoset has, and a
 * triangle strip (PTYP 5) the shadows skip. */
static size_t TS_Mdx(uint8_t *out) {
    uint8_t *p = out;
#define TS_PUT(v) (memcpy(p, &(uint32_t){ (uint32_t)(v) }, 4), p += 4)
#define TS_TAG(a, b, c, d) TS_PUT(MAKEFOURCC(a, b, c, d))
    TS_TAG('M', 'D', 'L', 'X'), TS_TAG('V', 'E', 'R', 'S'), TS_PUT(4), TS_PUT(800), TS_TAG('G', 'E', 'O', 'S');
    uint8_t *geos = p;
    TS_PUT(0);
    for (uint32_t g = 0; g < 2; g++) {
        uint8_t *start = p;
        float const verts[3][3] = { { 1, 2, 3 }, { -4, 5, 6 }, { 7, -8, 9 + 10.0f * g } };
        uint16_t const corners[3] = { 0, 1, 2 };
        TS_PUT(0), TS_TAG('V', 'R', 'T', 'X'), TS_PUT(3), memcpy(p, verts, sizeof(verts)), p += sizeof(verts);
        TS_TAG('N', 'R', 'M', 'S'), TS_PUT(3), memset(p, 0, sizeof(verts)), p += sizeof(verts);
        TS_TAG('P', 'T', 'Y', 'P'), TS_PUT(1), TS_PUT(g ? 5 : 4), TS_TAG('P', 'C', 'N', 'T'), TS_PUT(1), TS_PUT(3);
        TS_TAG('P', 'V', 'T', 'X'), TS_PUT(3), memcpy(p, corners, sizeof(corners)), p += sizeof(corners);
        TS_TAG('G', 'N', 'D', 'X'), TS_PUT(3), memset(p, 0, 3), p += 3;
        TS_TAG('M', 'T', 'G', 'C'), TS_PUT(1), TS_PUT(1), TS_TAG('M', 'A', 'T', 'S'), TS_PUT(1), TS_PUT(0);
        memset(p, 0, 40), p += 40, TS_PUT(1), memset(p, 0, 28), p += 28; /* material to extent, one more extent */
        TS_TAG('U', 'V', 'A', 'S'), TS_PUT(1), TS_TAG('U', 'V', 'B', 'S'), TS_PUT(3), memset(p, 0, 24), p += 24;
        memcpy(start, &(uint32_t){ (uint32_t)(p - start) }, 4);
    }
    memcpy(geos, &(uint32_t){ (uint32_t)(p - geos - 4) }, 4);
#undef TS_TAG
#undef TS_PUT
    return (size_t)(p - out);
}

/* The model reader keeps a triangle list's vertices and corners, skips a geoset of other primitives and refuses a
 * file that is no MDX or whose chunk runs past its end. */
TEST(shadows, reads_an_mdx_model) {
    uint8_t mdx[TS_MDX];
    size_t const size = TS_Mdx(mdx);
    T_ASSERT(size <= sizeof(mdx));
    w3Mesh_t *mesh = W3_ReadMesh(mdx, size);
    T_NOT_NULL(mesh);
    if (mesh) {
        T_EQ(ARRAY_COUNT(mesh->verts), 3u);
        T_EQ(ARRAY_COUNT(mesh->corners), 3u);
        T_ASSERT(mesh->corners[0] == 0 && mesh->corners[1] == 1 && mesh->corners[2] == 2);
        T_ASSERT(mesh->mins.x == -4 && mesh->mins.y == -8 && mesh->maxs.x == 7 && mesh->maxs.z == 9);
    }
    free(mesh);
    mdx[0] = 'X';
    T_NULL(W3_ReadMesh(mdx, size));
    mdx[0] = 'M';
    T_NULL(W3_ReadMesh(mdx, size - 1));
}

/* A shadow doodad darkens the cells under it and those along the sun up to where its top's shadow falls: TS_BOX by
 * TS_SCALE is 64 wide (cells 15-16 around 512, 512), TS_BOX_TOP by TS_SCALE 128 high, so its shadow reaches 128 east
 * and 64 north. A doodad no table bakes casts nothing. */
TEST(shadows, a_doodad_casts_along_the_sun) {
    TS_Begin();
    TS_Place(0, MAKEFOURCC('X', 'B', 'o', 'x'), 512, 512);
    TS_Place(1, MAKEFOURCC('X', 'N', 'o', 'n'), 128, 128);
    TS_BakeAll();
    T_ASSERT(TS_Cell(15, 15) == W3_SHADOW_DARK && TS_Cell(16, 16) == W3_SHADOW_DARK); /* under it */
    T_EQ(TS_Cell(18, 17), W3_SHADOW_DARK); /* its ray meets the box 48 to 112 up */
    T_EQ(TS_Cell(20, 18), W3_SHADOW_DARK); /* 112 to 128 up, the top */
    T_EQ(TS_Cell(22, 19), 0);              /* past its top */
    T_ASSERT(TS_Cell(14, 16) == 0 && TS_Cell(16, 13) == 0); /* west and south: against the sun */
    T_ASSERT(TS_Cell(4, 4) == 0 && TS_Cell(5, 5) == 0);    /* XNon at 128, 128 */
    T_ASSERT(TS_Dark() > 8 && TS_Dark() < 40);
    w3CellRect_t r;
    T_ASSERT(W3_CasterCells(&ts.in, &ts.placed[0], &r));
    T_ASSERT(r.x <= 15 && r.y <= 15 && r.x + r.w >= 17 && r.y + r.h >= 17 && r.w <= 4 && r.h <= 4);
    T_ASSERT(!W3_CasterCells(&ts.in, &ts.placed[1], &r));
}

/* A cliff's model is its tile's height: the four tiles around the raised vertex (4, 4) stand a layer up as the cliff
 * model's quad, cells 12-19, and shade the ground east and north of them. The model is asked for by the corners'
 * layers (north-west, north-east, south-east, south-west), the tile's cliff type and its south-west vertex's
 * variation. */
TEST(shadows, a_cliff_shades_its_low_side) {
    TS_Begin();
    TS_Raise();
    TS_V(3, 3)->detail = 2 << 5; /* cliff variation 2 on tile (3, 3)'s south-west corner */
    TS_BakeAll();
    T_EQ(TS_Cell(16, 16), 0);              /* on top */
    T_EQ(TS_Cell(11, 16), 0);              /* west of it */
    T_EQ(TS_Cell(21, 17), W3_SHADOW_DARK); /* east: its ray meets the cliff's top 128 up */
    T_EQ(TS_Cell(17, 20), W3_SHADOW_DARK); /* north */
    T_EQ(TS_Cell(25, 16), 0);              /* past the top's shadow */
    bool seen[4] = { false };
    static char const *const cfgs[4] = { "BAAA", "ABAA", "AABA", "AAAB" }; /* tiles (4, 3), (3, 3), (3, 4), (4, 4) */
    FOR_LOOP(i, MIN(ts.asked, TS_ASKED)) FOR_LOOP(c, 4) {
        if (strcmp(ts.cfgs[i], cfgs[c])) continue;
        seen[c] = true;
        T_EQ(ts.types[i], TS_CLIFF_ID);
        T_EQ(ts.variations[i], c == 1 ? 2u : 0u);
    }
    T_ASSERT(seen[0] && seen[1] && seen[2] && seen[3]);
}

/* The baker names a cliff tile's model by 1.29.2's rule, as the renderer does (W3E_ClassifyCell). A straight ramp up
 * one layer beside a plateau asks for the transitions BHLA and HBAL at its sides, never an X or C one; BattleShips
 * Allstars 2.90F's (epicwar 944) war3map.w3e vertices 39..44 by 14..19, here at 2..7, ask for the ordinary cliff AABC
 * at tile (41, 16), a ramp's side against a deeper drop, not a CliffTransALHC0.mdx the game data lacks. A v11
 * vertex's ground byte 0x10 is its ramp flag. */
TEST(shadows, ramp_tiles_ask_for_the_models_1_29_2_names) {
    static char const *const rows[6] = { "4r4r4.3.3.3.", "4.4.4.3.3.3.", "4.4.4.3r3r3r", "3.2.2.2r2r2r",
                                         "3.3.2.2r2r2r", "3.3.2.2.2.2." }; /* rows 14 up, columns 39 east */
    bool left = false, right = false, side = false;
    TS_Begin();
    FOR_LOOP(y, TS_SIDE) FOR_LOOP(x, TS_SIDE) {
        bool const on = x >= 3 && x <= 5;
        TS_V(x, y)->cliff = (uint8_t)(2 + (y >= 4)), TS_V(x, y)->ground = on && y >= 2 && y <= 4 ? 0x10 : 0;
    }
    TS_BakeAll();
    FOR_LOOP(i, MIN(ts.asked, TS_ASKED)) {
        T_ASSERT(!ts.ramps[i] || !strpbrk(ts.cfgs[i], "XC"));
        left |= ts.ramps[i] && !strcmp(ts.cfgs[i], "BHLA"), right |= ts.ramps[i] && !strcmp(ts.cfgs[i], "HBAL");
    }
    T_ASSERT(ts.asked <= TS_ASKED);
    T_ASSERT(left && right);
    TS_Begin();
    FOR_LOOP(y, 6) FOR_LOOP(x, 6) {
        w3eVertex_t *v = TS_V(2 + x, 2 + y);
        v->cliff = (uint8_t)(rows[y][2 * x] - '0'), v->ground = rows[y][2 * x + 1] == 'r' ? 0x10 : 0;
    }
    TS_BakeAll();
    FOR_LOOP(i, MIN(ts.asked, TS_ASKED)) {
        T_ASSERT(strcmp(ts.cfgs[i], "ALHC"));
        T_ASSERT(!ts.ramps[i] || !strpbrk(ts.cfgs[i], "XC"));
        side |= !strcmp(ts.cfgs[i], "AABC") && !ts.ramps[i];
    }
    T_ASSERT(ts.asked <= TS_ASKED);
    T_ASSERT(side);
}

/* A bake of a rectangle writes only its cells, and they are what a bake of the whole map makes there. */
TEST(shadows, a_rebuild_stays_in_its_rect) {
    uint8_t full[TS_CELLS * TS_CELLS];
    TS_Begin();
    TS_Raise();
    TS_Place(0, MAKEFOURCC('X', 'B', 'o', 'x'), 256, 704);
    TS_BakeAll();
    memcpy(full, ts.cells, sizeof(full));
    memset(ts.cells, TS_UNSET, sizeof(ts.cells));
    w3CellRect_t const r = { 18, 6, 9, 20 };
    T_ASSERT(TS_Bake(r));
    uint32_t wrong = 0, baked = 0;
    FOR_LOOP(y, TS_CELLS) FOR_LOOP(x, TS_CELLS) {
        bool const in = x >= 18 && x < 27 && y >= 6 && y < 26;
        wrong += TS_Cell(x, y) != (in ? full[y * TS_CELLS + x] : TS_UNSET), baked += in && TS_Cell(x, y);
    }
    T_EQ(wrong, 0u);
    T_ASSERT(baked > 0); /* the cliff's shadow falls into it */
    T_ASSERT(TS_Bake((w3CellRect_t){ -5, -5, 40, 40 })); /* past the map: clipped */
    T_ASSERT(!memcmp(full, ts.cells, sizeof(full)));
}

/* The cells an edit can change hold every cell it changes: a raised vertex's W3_VertexShadows, a moved doodad's
 * W3_ShadowsOver of its cells where it stood and where it stands. Baking only those after the edit leaves the map as a
 * bake of the whole edited map. */
TEST(shadows, an_edit_changes_only_the_cells_it_names) {
    uint8_t full[TS_CELLS * TS_CELLS];
    TS_Begin();
    TS_Place(0, MAKEFOURCC('X', 'B', 'o', 'x'), 256, 256);
    TS_BakeAll();
    uint32_t const flat = TS_Dark();
    TS_Raise();
    w3CellRect_t const vr = W3_VertexShadows(&ts.in, 4, 4, 1, 1);
    T_ASSERT(vr.x <= 12 && vr.y <= 12 && vr.x + vr.w >= 24 && vr.y + vr.h >= 22);
    T_ASSERT(TS_Bake(vr));
    memcpy(full, ts.cells, sizeof(full));
    TS_BakeAll();
    T_ASSERT(!memcmp(full, ts.cells, sizeof(full)));
    T_ASSERT(TS_Dark() > flat);

    w3CellRect_t from, to;
    T_ASSERT(W3_CasterCells(&ts.in, &ts.placed[0], &from));
    ts.placed[0].pos[0] = 640, ts.placed[0].pos[1] = 128;
    T_ASSERT(W3_CasterCells(&ts.in, &ts.placed[0], &to));
    T_ASSERT(TS_Bake(W3_ShadowsOver(&ts.in, from)) && TS_Bake(W3_ShadowsOver(&ts.in, to)));
    memcpy(full, ts.cells, sizeof(full));
    TS_BakeAll();
    T_ASSERT(!memcmp(full, ts.cells, sizeof(full)));
    T_ASSERT(TS_Cell(8, 8) == 0 && TS_Cell(20, 4) == W3_SHADOW_DARK); /* lit where it stood, dark where it stands */
}

/* The sun must shine down onto a map of at least one tile; otherwise nothing is baked. The cells are one per pathing
 * cell of the terrain. */
TEST(shadows, needs_a_sun_above_and_cells_that_fit) {
    TS_Begin();
    ts.in.light.z = 0.1f;
    T_ASSERT(!TS_Bake((w3CellRect_t){ 0, 0, TS_CELLS, TS_CELLS }));
    T_EQ(ts.cells[0], TS_UNSET);
    T_ASSERT(W3_ShadowsFit(&ts.w3e, TS_CELLS * TS_CELLS));
    T_ASSERT(!W3_ShadowsFit(&ts.w3e, TS_CELLS * TS_CELLS - 1));
    ts.w3e.width = 1;
    T_ASSERT(!W3_ShadowsFit(&ts.w3e, 0));
}
