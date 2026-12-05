/*
 * test_pathing.c - war3map.wpm as World Editor 1.29.2 builds it (games/warcraft-3/common/w3_pathing.c,
 * docs/editor.md#pathing), on a terrain built here: 5 by 5 vertices, 4 by 4 tiles, 16 by 16 cells, its south-west corner
 * at the world's origin, flat ground at height zero on layer 2. The water height is TP_SHA, no stock Water.slk value, and
 * the tile flags and footprints are the test's own, so no rule can pass on a retail constant.
 */
#include <stdlib.h>
#include <string.h>

#include "games/warcraft-3/common/w3_pathing.h"
#include "test.h"

#define TP_SIDE 5     // vertices per side of the test terrain
#define TP_CELLS 16   // cells per side: (TP_SIDE - 1) * W3_PATH_SCALE
#define TP_SHA -0.5f  // tiles; the test tileset's water height, none of the stock -0.7, -0.6, -0.75 and -1.5
#define TP_UNSET 0x01 // a cell flag no rule writes: a cell still holding it was not rebuilt
#define TP_TGA 64     // bytes; the largest test TGA, 18 header bytes and 2 by 3 pixels of 3 bytes

/* The test map: terrain, pathing cells, doodads and the pathing input over them. */
typedef struct {
    w3eVertex_t verts[TP_SIDE * TP_SIDE];
    uint32_t grounds[2];
    w3eFile_t w3e;
    uint8_t cells[TP_CELLS * TP_CELLS];
    wpmFile_t wpm;
    dooDoodad_t placed[4];
    dooFile_t doo;
    w3Pathing_t in;
    w3Footprint_t *feet[3];
} tpMap_t;

/* Pixel channels of a test TGA, one per pixel from the south-west: TP_R red, TP_G green, TP_B blue. */
enum { TP_R = 1, TP_G = 2, TP_B = 4 };
enum { FOOT_TEST, FOOT_BRIDGE, FOOT_PEG, FOOT_COUNT };

/* The objects the test stamp knows: XTst an asymmetric doodad, XBrg a bridge, XPeg a one-cell doodad. */
static struct { uint32_t id; uint32_t foot; bool clears; } const tp_stamps[] = {
    { MAKEFOURCC('X', 'T', 's', 't'), FOOT_TEST, false },
    { MAKEFOURCC('X', 'B', 'r', 'g'), FOOT_BRIDGE, true },
    { MAKEFOURCC('X', 'P', 'e', 'g'), FOOT_PEG, false },
};

/* 2 by 3, rows from the south: red, green | blue, none | none, all three. */
static uint8_t const tp_test_px[] = { TP_R, TP_G, TP_B, 0, 0, TP_R | TP_G | TP_B };
static uint8_t const tp_bridge_px[] = { TP_R, 0, TP_R, TP_R }; /* 2 by 2: its south-east pixel is empty */
static uint8_t const tp_peg_px[] = { TP_G };

static tpMap_t tp;

static w3Stamp_t TP_Stamp(uint32_t id, void *user) {
    (void)user;
    FOR_LOOP(i, sizeof(tp_stamps) / sizeof(*tp_stamps))
        if (tp_stamps[i].id == id) return (w3Stamp_t){ tp.feet[tp_stamps[i].foot], tp_stamps[i].clears };
    return (w3Stamp_t){ NULL, false };
}

/* A 24-bit TGA of w by h pixels into out, stored from the bottom row as every PathTextures file is, or from the top. */
static size_t TP_Tga(uint8_t *out, uint8_t w, uint8_t h, uint8_t const *px, bool top) {
    uint8_t const head[18] = { [2] = 2, [12] = w, [14] = h, [16] = 24, [17] = top ? 0x20 : 0 };
    uint8_t *p = out + sizeof(head);
    memcpy(out, head, sizeof(head));
    FOR_LOOP(i, h) FOR_LOOP(x, w) {
        uint8_t const c = px[(top ? h - 1 - i : i) * w + x];
        *p++ = c & TP_B ? 255 : 0, *p++ = c & TP_G ? 255 : 0, *p++ = c & TP_R ? 255 : 0;
    }
    return (size_t)(p - out);
}

static w3Footprint_t *TP_Foot(uint8_t w, uint8_t h, uint8_t const *px) {
    uint8_t tga[TP_TGA];
    return W3_ReadFootprint(tga, TP_Tga(tga, w, h, px, false));
}

/* Flat ground at zero on layer 2 and ground tile 0, no water, every cell TP_UNSET, no doodads. */
static void TP_Begin(void) {
    FOR_LOOP(i, FOOT_COUNT) free(tp.feet[i]);
    memset(&tp, 0, sizeof(tp));
    FOR_LOOP(i, TP_SIDE * TP_SIDE) tp.verts[i] = (w3eVertex_t){ .height = 0x2000, .cliff = 2 };
    tp.w3e = (w3eFile_t){ .version = 11, .tileset = 'L', .width = TP_SIDE, .height = TP_SIDE };
    tp.w3e.grounds = tp.grounds, ARRAY_COUNT(tp.w3e.grounds) = 2;
    tp.w3e.verts = tp.verts, ARRAY_COUNT(tp.w3e.verts) = TP_SIDE * TP_SIDE;
    tp.wpm = (wpmFile_t){ .width = TP_CELLS, .height = TP_CELLS };
    tp.wpm.cells = tp.cells, ARRAY_COUNT(tp.wpm.cells) = TP_CELLS * TP_CELLS;
    tp.doo.doodads = tp.placed;
    tp.in = (w3Pathing_t){ .w3e = &tp.w3e, .doo = &tp.doo, .water = TP_SHA, .stamp = TP_Stamp };
    memset(tp.cells, TP_UNSET, sizeof(tp.cells));
    tp.feet[FOOT_TEST] = TP_Foot(2, 3, tp_test_px);
    tp.feet[FOOT_BRIDGE] = TP_Foot(2, 2, tp_bridge_px);
    tp.feet[FOOT_PEG] = TP_Foot(1, 1, tp_peg_px);
}

static w3eVertex_t *TP_V(uint32_t x, uint32_t y) { return &tp.verts[y * TP_SIDE + x]; }
static uint8_t TP_Cell(uint32_t x, uint32_t y) { return tp.cells[y * TP_CELLS + x]; }
static void TP_Build(void) { T_ASSERT(W3_BuildPathing(&tp.in, &tp.wpm, (w3CellRect_t){ 0, 0, TP_CELLS, TP_CELLS })); }

/* Water depth world units deep over a vertex whose ground is at zero: TP_SHA puts the surface 64 below the level. */
static void TP_Water(uint32_t x, uint32_t y, int32_t depth) {
    TP_V(x, y)->ground |= 0x40, TP_V(x, y)->water = (uint16_t)(0x2000 + 4 * (64 + depth));
}

/* A doodad at a world point, turned by angle radians. */
static void TP_Place(char const id[4], float x, float y, float angle) {
    tp.placed[ARRAY_COUNT(tp.doo.doodads)++] = (dooDoodad_t){ .id = MAKEFOURCC(id[0], id[1], id[2], id[3]),
                                                             .pos = { x, y, 0 }, .angle = angle };
}

/* The nearest corner's ground tile gives a cell its flags; the map edge and the boundary close a tile's 16 cells to
 * everything; blight marks the cells nearest it. */
TEST(pathing, cells_follow_tiles_edges_boundary_and_blight) {
    TP_Begin();
    T_EQ(W3_TilePathing(false, true, true), WC3_PATH_UNWALKABLE);
    T_EQ(W3_TilePathing(true, false, true), WC3_PATH_UNFLYABLE);
    T_EQ(W3_TilePathing(true, true, false), WC3_PATH_UNBUILDABLE);
    tp.in.tiles[1] = W3_TilePathing(true, false, false);
    TP_V(2, 2)->ground = 1;
    TP_V(0, 0)->water = 0x4000; /* the map edge */
    TP_V(3, 3)->ground |= 0x80; /* the boundary */
    TP_V(1, 3)->ground |= 0x20; /* blight */
    TP_Build();
    FOR_LOOP(i, 16) T_EQ(TP_Cell(i % 4, i / 4), W3_PATH_EDGE);
    FOR_LOOP(i, 16) T_EQ(TP_Cell(12 + i % 4, 12 + i / 4), W3_PATH_EDGE);
    T_EQ(TP_Cell(4, 0), WC3_PATH_UNSWIMMABLE);
    T_EQ(TP_Cell(6, 6), WC3_PATH_UNSWIMMABLE | WC3_PATH_UNFLYABLE | WC3_PATH_UNBUILDABLE);
    T_EQ(TP_Cell(9, 9), WC3_PATH_UNSWIMMABLE | WC3_PATH_UNFLYABLE | WC3_PATH_UNBUILDABLE);
    T_EQ(TP_Cell(5, 5), WC3_PATH_UNSWIMMABLE); /* nearest vertex (1, 1) */
    T_EQ(TP_Cell(10, 6), WC3_PATH_UNSWIMMABLE); /* nearest vertex (3, 2) */
    T_EQ(TP_Cell(4, 12), WC3_PATH_UNSWIMMABLE | WC3_PATH_BLIGHTED);
    T_EQ(TP_Cell(2, 10), WC3_PATH_UNSWIMMABLE | WC3_PATH_BLIGHTED);
    T_EQ(TP_Cell(6, 12), WC3_PATH_UNSWIMMABLE);
}

/* Water over the nearest corner: more than W3_PATH_DEEP deep is deep water, else shallow where the cell's whole tile is
 * under water and shore (dry ground that takes no building) where it is not. A corner with the water flag whose ground
 * is above the surface is dry. */
TEST(pathing, water_depth_makes_shallow_deep_and_shore) {
    uint8_t const shallow = WC3_PATH_UNBUILDABLE, deep = WC3_PATH_UNBUILDABLE | WC3_PATH_UNWALKABLE;
    uint8_t const shore = WC3_PATH_UNSWIMMABLE | WC3_PATH_UNBUILDABLE;
    TP_Begin();
    FOR_LOOP(y, TP_SIDE) TP_Water(2, y, 30), TP_Water(3, y, 52), TP_Water(4, y, 53);
    TP_Water(1, 4, -10);
    TP_Build();
    T_EQ(TP_Cell(9, 1), shallow);  /* nearest (2, 0), tile (2, 0) all wet */
    T_EQ(TP_Cell(12, 5), shallow); /* nearest (3, 1): 52 deep is not deep */
    T_EQ(TP_Cell(14, 5), deep);    /* nearest (4, 1): 53 deep */
    T_EQ(TP_Cell(7, 1), shore);    /* nearest (2, 0), tile (1, 0) half dry */
    T_EQ(TP_Cell(5, 1), WC3_PATH_UNSWIMMABLE); /* nearest (1, 0): no water */
    T_EQ(TP_Cell(4, 15), WC3_PATH_UNSWIMMABLE); /* nearest (1, 4): its ground is above the water */
    tp.in.water = TP_SHA - 0.25f; /* 32 world units lower: (2, y) is dry, (3, y) and (4, y) 20 and 21 deep */
    TP_Build();
    T_EQ(TP_Cell(9, 1), WC3_PATH_UNSWIMMABLE);
    T_EQ(TP_Cell(10, 5), shore);
    T_EQ(TP_Cell(13, 5), shallow);
    T_EQ(TP_Cell(14, 5), shallow);
}

/* A tile whose corners lie on different layers is a wall, unless all four are ramp, or deep water covers it. A ramp's
 * low end lies half a layer up, so water that reaches its unlifted ground can leave it dry. Impassable water is a wall,
 * and so is a cliff under it. */
TEST(pathing, cliffs_wall_off_unless_ramp_or_deep_water) {
    TP_Begin();
    FOR_LOOP(x, TP_SIDE) FOR_LOOP(y, TP_SIDE) TP_V(x, y)->cliff = y >= 3 ? 3 : 2;
    FOR_LOOP(y, 3) TP_V(1, y + 1)->ground |= 0x10, TP_V(2, y + 1)->ground |= 0x10; /* a ramp from row 1 up to row 3 */
    FOR_LOOP(y, TP_SIDE) TP_Water(4, y, 200), TP_Water(3, y, 200);
    TP_Water(1, 2, 30), TP_Water(0, 2, 30);
    TP_Build();
    T_EQ(TP_Cell(0, 9), W3_PATH_WALL);        /* tile (0, 2), nearest (0, 2): wet, but a cliff */
    T_EQ(TP_Cell(5, 9), WC3_PATH_UNSWIMMABLE); /* tile (1, 2): all four corners ramp */
    T_EQ(TP_Cell(4, 7), WC3_PATH_UNSWIMMABLE); /* nearest (1, 2), the ramp's low end, lifted out of the water */
    T_EQ(TP_Cell(1, 7), WC3_PATH_UNSWIMMABLE | WC3_PATH_UNBUILDABLE); /* nearest (0, 2): no ramp, under water */
    T_EQ(TP_Cell(13, 9), WC3_PATH_UNBUILDABLE | WC3_PATH_UNWALKABLE); /* tile (3, 2): a cliff under deep water */
    tp.in.impassable = true;
    TP_Build();
    T_EQ(TP_Cell(13, 9), W3_PATH_WALL);
    T_EQ(TP_Cell(13, 2), W3_PATH_WALL);
}

/* A pathing texture: red a wall, green no flying, blue no building; rows from the south as stored, or read the other
 * way when the file says its rows start at the top. */
TEST(pathing, footprints_read_their_channels_and_row_order) {
    uint8_t tga[TP_TGA];
    TP_Begin();
    w3Footprint_t const *f = tp.feet[FOOT_TEST];
    T_NOT_NULL(f);
    T_ASSERT(f->width == 2 && f->height == 3);
    uint8_t const want[] = { 0xC2, WC3_PATH_UNFLYABLE, WC3_PATH_UNBUILDABLE, 0, 0, W3_PATH_EDGE };
    T_ASSERT(!memcmp(f->cells, want, sizeof(want)));
    w3Footprint_t *top = W3_ReadFootprint(tga, TP_Tga(tga, 2, 3, tp_test_px, true));
    T_NOT_NULL(top);
    T_ASSERT(top && !memcmp(top->cells, want, sizeof(want)));
    free(top);
    size_t const size = TP_Tga(tga, 2, 3, tp_test_px, false);
    T_NULL(W3_ReadFootprint(tga, size - 1));
    tga[2] = 10; /* run-length encoded: not what the game reads */
    T_NULL(W3_ReadFootprint(tga, size));
}

/* A doodad's texture is drawn for an object facing 270 degrees and turns counter-clockwise with it, to the nearest
 * quarter turn, centred on its position. */
TEST(pathing, footprints_turn_with_their_doodad) {
    static struct { float angle; w3CellRect_t at; uint8_t cells[6]; } const turns[] = {
        { 1.5f * (float)M_PI, { 4, 3, 2, 3 }, { 0xC2, 0x44, 0x48, 0x40, 0x40, 0xCE } },
        { 0.0f, { 3, 4, 3, 2 }, { 0x40, 0x48, 0xC2, 0xCE, 0x40, 0x44 } },
        { 0.5f * (float)M_PI, { 4, 3, 2, 3 }, { 0xCE, 0x40, 0x40, 0x48, 0x44, 0xC2 } },
        { (float)M_PI, { 3, 4, 3, 2 }, { 0x44, 0x40, 0xCE, 0xC2, 0x48, 0x40 } },
    };
    FOR_LOOP(t, sizeof(turns) / sizeof(*turns)) {
        w3CellRect_t at;
        TP_Begin();
        TP_Place("XTst", 160, 160, turns[t].angle);
        T_ASSERT(W3_StampRect(&tp.in, &tp.placed[0], &at));
        T_ASSERT(!memcmp(&at, &turns[t].at, sizeof(at)));
        TP_Build();
        FOR_LOOP(i, 6) T_EQ(TP_Cell(at.x + i % at.w, at.y + i / at.w), turns[t].cells[i]);
        T_EQ(TP_Cell(at.x - 1, at.y), WC3_PATH_UNSWIMMABLE);
    }
}

/* A walkable destructable clears every cell its texture marks, in war3map.doo's order: what was stamped before it goes,
 * what comes after it stays. An object the stamp does not know stamps nothing. */
TEST(pathing, bridges_clear_in_placement_order) {
    TP_Begin();
    FOR_LOOP(x, TP_SIDE) FOR_LOOP(y, TP_SIDE) TP_V(x, y)->cliff = y >= 2 ? 3 : 2; /* tiles of row 1 are a cliff */
    TP_Place("XPeg", 144, 176, 1.5f * (float)M_PI);
    TP_Place("XBrg", 160, 160, 1.5f * (float)M_PI);
    TP_Place("XPeg", 176, 176, 1.5f * (float)M_PI);
    TP_Place("Zzzz", 112, 176, 1.5f * (float)M_PI);
    TP_Build();
    T_EQ(TP_Cell(4, 4), 0);
    T_EQ(TP_Cell(5, 4), W3_PATH_WALL); /* the bridge texture's empty corner */
    T_EQ(TP_Cell(4, 5), 0);            /* the first peg's green, cleared */
    T_EQ(TP_Cell(5, 5), WC3_PATH_UNFLYABLE);
    T_EQ(TP_Cell(3, 5), W3_PATH_WALL);
}

/* A rebuild writes only the cells of its rectangle, clipped to the map, stamps included; it refuses pathing that is not
 * as large as the terrain. W3_VertexCells covers the tiles around the vertices and the cells nearest them. */
TEST(pathing, rebuild_stays_inside_its_rectangle) {
    TP_Begin();
    TP_Place("XPeg", 80, 80, 0);
    TP_Place("XPeg", 112, 112, 0);
    T_ASSERT(W3_BuildPathing(&tp.in, &tp.wpm, (w3CellRect_t){ -2, -2, 5, 5 }));
    T_EQ(TP_Cell(0, 0), WC3_PATH_UNSWIMMABLE);
    T_EQ(TP_Cell(2, 2), WC3_PATH_UNSWIMMABLE | WC3_PATH_UNFLYABLE);
    T_EQ(TP_Cell(3, 0), TP_UNSET);
    T_EQ(TP_Cell(0, 3), TP_UNSET);
    T_EQ(TP_Cell(3, 3), TP_UNSET);
    w3CellRect_t const r = W3_VertexCells(2, 1, 1, 1), want = { 4, 0, 8, 8 };
    T_ASSERT(!memcmp(&r, &want, sizeof(r)));
    memset(tp.cells, TP_UNSET, sizeof(tp.cells));
    tp.wpm.width = TP_CELLS - 1;
    T_ASSERT(!W3_PathingFits(&tp.w3e, &tp.wpm));
    T_ASSERT(!W3_BuildPathing(&tp.in, &tp.wpm, (w3CellRect_t){ 0, 0, TP_CELLS, TP_CELLS }));
    FOR_LOOP(i, TP_CELLS * TP_CELLS) T_EQ(tp.cells[i], TP_UNSET);
}

/* ------------------------------------------------------------------------------------------------ the tables */

/* A data file W3_LoadPathTables reads in the tables test: a table's text, or a pathing texture's bytes. */
typedef struct { cstring_t name; char const *text; uint8_t const *bytes; size_t size; } tpFile_t;

static tpFile_t tp_files[5];
static uint32_t tp_num_files;

static int TP_Read(cstring_t name, void **buf) {
    FOR_LOOP(i, tp_num_files) {
        if (strcasecmp(tp_files[i].name, name)) continue;
        size_t const size = tp_files[i].text ? strlen(tp_files[i].text) : tp_files[i].size;
        *buf = malloc(MAX(size, 1u));
        memcpy(*buf, tp_files[i].text ? (void const *)tp_files[i].text : tp_files[i].bytes, size);
        return (int)size;
    }
    return -1;
}

static void TP_Release(void *buf) { free(buf); }

static char const tp_terrain_slk[] = "ID;PWXL;N;E\nB;X4;Y3;D0\nC;Y1;X1;K\"tileID\"\nC;Y1;X2;K\"walkable\"\n"
    "C;Y1;X3;K\"flyable\"\nC;Y1;X4;K\"buildable\"\nC;Y2;X1;K\"Xdrt\"\nC;Y2;X2;K1\nC;Y2;X3;K1\nC;Y2;X4;K1\n"
    "C;Y3;X1;K\"Xbld\"\nC;Y3;X2;K0\nC;Y3;X3;K1\nC;Y3;X4;K0\nE\n";
static char const tp_water_slk[] = "ID;PWXL;N;E\nB;X3;Y2;D0\nC;Y1;X1;K\"waterID\"\nC;Y1;X2;K\"height\"\n"
    "C;Y1;X3;K\"impassable\"\nC;Y2;X1;K\"LSha\"\nC;Y2;X2;K-0.5\nC;Y2;X3;K1\nE\n";
static char const tp_doodads_slk[] = "ID;PWXL;N;E\nB;X2;Y4;D0\nC;Y1;X1;K\"doodID\"\nC;Y1;X2;K\"pathTex\"\n"
    "C;Y2;X1;K\"XTst\"\nC;Y2;X2;K\"PathTextures\\XTest.tga\"\nC;Y3;X1;K\"XNon\"\nC;Y3;X2;K\"none\"\n"
    "C;Y4;X1;K\"XMis\"\nC;Y4;X2;K\"PathTextures\\Missing.tga\"\nE\n";
static char const tp_destructs_slk[] = "ID;PWXL;N;E\nB;X3;Y3;D0\nC;Y1;X1;K\"DestructableID\"\n"
    "C;Y1;X2;K\"pathTex\"\nC;Y1;X3;K\"walkable\"\nC;Y2;X1;K\"XBrg\"\nC;Y2;X2;K\"PathTextures\\XTest.tga\"\n"
    "C;Y2;X3;K1\nC;Y3;X1;K\"XBar\"\nC;Y3;X2;K\"PathTextures\\XTest.tga\"\nC;Y3;X3;K0\nE\n";

/* The tables give a map its water, its ground tiles' flags and its stamps: a doodad its texture, a walkable
 * destructable a clearing, anything else nothing. Without a table the load says so. */
TEST(pathing, tables_give_water_tiles_and_stamps) {
    uint8_t tga[TP_TGA];
    size_t const size = TP_Tga(tga, 2, 3, tp_test_px, false);
    tp_files[0] = (tpFile_t){ "TerrainArt\\Terrain.slk", tp_terrain_slk };
    tp_files[1] = (tpFile_t){ "TerrainArt\\Water.slk", tp_water_slk };
    tp_files[2] = (tpFile_t){ "Doodads\\Doodads.slk", tp_doodads_slk };
    tp_files[3] = (tpFile_t){ "Units\\DestructableData.slk", tp_destructs_slk };
    tp_files[4] = (tpFile_t){ "PathTextures\\XTest.tga", NULL, tga, size };
    tp_num_files = 5;
    w3PathTables_t t = { .read = TP_Read, .release = TP_Release };
    T_ASSERT(W3_LoadPathTables(&t));
    TP_Begin();
    tp.grounds[0] = MAKEFOURCC('X', 'd', 'r', 't'), tp.grounds[1] = MAKEFOURCC('X', 'b', 'l', 'd');
    TP_Place("XTst", 160, 160, 0), TP_Place("XMis", 0, 0, 0), TP_Place("Zzzz", 0, 0, 0);
    w3Pathing_t in = { .w3e = &tp.w3e, .doo = &tp.doo };
    W3_PathingFor(&t, &in, "test");
    T_FEQ(in.water, -0.5f, 1e-6f);
    T_ASSERT(in.impassable);
    T_ASSERT(in.tiles[0] == 0 && in.tiles[1] == (WC3_PATH_UNWALKABLE | WC3_PATH_UNBUILDABLE));
    w3Stamp_t s = in.stamp(MAKEFOURCC('X', 'T', 's', 't'), in.user);
    T_ASSERT(s.foot && !s.clears && s.foot->width == 2 && s.foot->cells[0] == 0xC2);
    s = in.stamp(MAKEFOURCC('X', 'B', 'r', 'g'), in.user);
    T_ASSERT(s.foot && s.clears);
    T_NULL(in.stamp(MAKEFOURCC('X', 'B', 'a', 'r'), in.user).foot); /* not walkable: the game places it */
    T_NULL(in.stamp(MAKEFOURCC('X', 'N', 'o', 'n'), in.user).foot);
    T_NULL(in.stamp(MAKEFOURCC('X', 'M', 'i', 's'), in.user).foot); /* its texture is not in the data */
    T_NULL(in.stamp(MAKEFOURCC('Z', 'z', 'z', 'z'), in.user).foot);
    T_EQ(ARRAY_COUNT(t.feet), 2u); /* XTest.tga once, Missing.tga once */
    W3_FreePathTables(&t);
    tp_num_files = 3;
    T_ASSERT(!W3_LoadPathTables(&t));
    W3_FreePathTables(&t);
    TP_Begin();
}
