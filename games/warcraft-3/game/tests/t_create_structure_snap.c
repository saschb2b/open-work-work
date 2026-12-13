#ifdef BZ_TESTS
/*
 * Where CreateUnit puts a structure, measured in 1.29.2 on a flat map (tools/parity/probes/structure.j,
 * docs/games/warcraft-3/create-structure-snap.md). The centre is truncated toward zero to the 64 grid, then moved 32
 * further from zero on an axis whose footprint is an odd number of 64-unit steps wide. A footprint over unbuildable
 * cells or a ground unit walks rings of 64-unit steps round that centre in the order of the unit free-spot search and
 * takes the first clear one. Open Work Work put the structure exactly where it was asked (#684).
 */
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);
void setup_test_pathmap(uint32_t width, uint32_t height, uint8_t const *cells);
void CM_SetupTestWorldBounds(box2_t const *bounds);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);

#define CSS_CELLS 256 // pathing cells per side; 8192 units, room for Lost Temple's measured pairs near (-3560, -3256)
#define CSS_HALF 4096.0f // world units; half the map's side, the map centred on the origin as the probe map is
#define CSS_PATCH 128.0f // world units; the probe's blocked patch, 4x4 pathing cells
#define CSS_EPS 0.01f // world units; positions are exact multiples of 32

enum {
    CSS_FARM = MAKEFOURCC('h','h','o','u'),
    CSS_ZIG = MAKEFOURCC('u','z','i','g'),
    CSS_MILL = MAKEFOURCC('h','l','u','m'),
};

/* The three structures of the probe with their 1.29.2 path textures: Farm 4x4, Ziggurat 6x6, Lumber Mill 10x10. */
static char const css_data_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"race\"\nC;Y1;X3;K\"pathTex\"\n"
    "C;Y2;X1;K\"hhou\"\nC;Y2;X2;K\"human\"\nC;Y2;X3;K\"PathTextures\\4x4SimpleSolid.tga\"\n"
    "C;Y3;X1;K\"uzig\"\nC;Y3;X2;K\"undead\"\nC;Y3;X3;K\"PathTextures\\6x6SimpleSolid.tga\"\n"
    "C;Y4;X1;K\"hlum\"\nC;Y4;X2;K\"human\"\nC;Y4;X3;K\"PathTextures\\10x10SimpleSolid.tga\"\n"
    "E\n";
/* Their 1.29.2 placement columns: all prevent "unbuildable", the Ziggurat requires "blighted". */
static char const css_balance_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"isbldg\"\nC;Y1;X3;K\"preventPlace\"\nC;Y1;X4;K\"requirePlace\"\n"
    "C;Y2;X1;K\"hhou\"\nC;Y2;X2;K1\nC;Y2;X3;K\"unbuildable\"\nC;Y2;X4;K\"_\"\n"
    "C;Y3;X1;K\"uzig\"\nC;Y3;X2;K1\nC;Y3;X3;K\"unbuildable\"\nC;Y3;X4;K\"blighted\"\n"
    "C;Y4;X1;K\"hlum\"\nC;Y4;X2;K1\nC;Y4;X3;K\"unbuildable\"\nC;Y4;X4;K\"_\"\n"
    "E\n";
static char const css_ui_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\n"
    "C;Y2;X1;K\"hhou\"\nC;Y2;X2;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;Y3;X1;K\"uzig\"\nC;Y3;X2;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "C;Y4;X1;K\"hlum\"\nC;Y4;X2;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "E\n";

/* The swapped-in tables and asset reader of one test, and what they replaced. */
typedef struct {
    slkTestData_t *data, *balance, *ui, *old_data, *old_balance, *old_ui;
} cssFix_t;

static uint8_t css_pathmap[CSS_CELLS * CSS_CELLS];
static __typeof__(gi.AccessAsset) css_old_access;

/* A 24-bit TGA of SIZE texels, red and blue throughout (no-walk, unbuildable), as retail's *SimpleSolid.tga are. */
static gameAssetIO_t css_tga(uint32_t size) {
    uint8_t *tga = calloc(1, 18 + size * size * 3);
    tga[2] = 2, tga[12] = (uint8_t)size, tga[14] = (uint8_t)size, tga[16] = 24;
    FOR_LOOP(i, size * size) tga[18 + i * 3] = 255, tga[18 + i * 3 + 2] = 255;
    return (gameAssetIO_t){ .bytes = tga, .size = 18 + size * size * 3 };
}

/* Serves the three path textures; every other file comes from the fixture archive. */
static bool css_access_asset(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    if (mode == GAME_ASSET_READ && io && path) {
        if (!strcasecmp(path, "PathTextures\\4x4SimpleSolid.tga")) return *io = css_tga(4), true;
        if (!strcasecmp(path, "PathTextures\\6x6SimpleSolid.tga")) return *io = css_tga(6), true;
        if (!strcasecmp(path, "PathTextures\\10x10SimpleSolid.tga")) return *io = css_tga(10), true;
    }
    return css_old_access(path, mode, io);
}

/* Republishes the pathmap and bakes the live structures' footprints over it. */
static void css_publish(void) {
    setup_test_pathmap(CSS_CELLS, CSS_CELLS, css_pathmap);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { -CSS_HALF, -CSS_HALF }, .max = { CSS_HALF, CSS_HALF }));
    CM_BakeStaticObstacles();
}

static cssFix_t css_install(void) {
    cssFix_t f = { parse_slk_string(css_data_slk), parse_slk_string(css_balance_slk), parse_slk_string(css_ui_slk) };
    reset_entities();
    setup_test_world();
    memset(css_pathmap, 0, sizeof(css_pathmap));
    css_publish();
    G_BlightInit();
    f.old_data = G_SetSLKRows("UnitData", f.data);
    f.old_balance = G_SetSLKRows("UnitBalance", f.balance);
    f.old_ui = G_SetSLKRows("UnitUI", f.ui);
    css_old_access = gi.AccessAsset;
    gi.AccessAsset = css_access_asset;
    return f;
}

static void css_restore(cssFix_t f) {
    reset_entities();
    gi.AccessAsset = css_old_access;
    free_slk_rows(G_SetSLKRows("UnitUI", f.old_ui));
    free_slk_rows(G_SetSLKRows("UnitBalance", f.old_balance));
    free_slk_rows(G_SetSLKRows("UnitData", f.old_data));
    memset(css_pathmap, 0, sizeof(css_pathmap));
    setup_test_world();
}

/* Sets FLAGS on the probe's 128x128 patch whose south-west corner is (px, py), or clears it with 0. */
static void css_patch(float px, float py, uint8_t flags) {
    int const x0 = (int)((px + CSS_HALF) / 32.0f), y0 = (int)((py + CSS_HALF) / 32.0f);
    FOR_LOOP(y, 4) FOR_LOOP(x, 4) css_pathmap[(y0 + y) * CSS_CELLS + x0 + x] = flags;
    css_publish();
}

/* CreateUnit's entry, then where the structure stands; it is removed again unless KEEP. */
static vec2_t css_create(uint32_t type, float x, float y, bool keep) {
    edict_t *unit = unit_create(0, type, &MAKE(vec2_t, x, y), 270.0f);
    vec2_t at = unit ? unit->s.origin2 : MAKE(vec2_t, NAN, NAN);
    if (unit && !keep) G_FreeEdict(unit), CM_BakeStaticObstacles();
    return at;
}

#define CSS_AT(type, ax, ay, ex, ey) do { \
    vec2_t const at_ = css_create(type, ax, ay, false); \
    T_FEQ(at_.x, ex, CSS_EPS); T_FEQ(at_.y, ey, CSS_EPS); \
} while (0)

/* Measured pairs: the flat probe's grid and zero scenes, and two of Lost Temple's 24 structures (route probe s6). The
 * map has no Blight, so the Ziggurat fits nowhere and keeps its snapped centre, as it did in 1.29.2. */
TEST(wc3_create_structure_snap, centre_snaps_to_the_64_grid) {
    cssFix_t f = css_install();
    CSS_AT(CSS_FARM, -1016.0f, -1016.0f, -960.0f, -960.0f);
    CSS_AT(CSS_FARM, 1087.0f, 1024.0f, 1024.0f, 1024.0f);
    CSS_AT(CSS_FARM, 1024.0f, 1087.0f, 1024.0f, 1024.0f);
    CSS_AT(CSS_FARM, 8.0f, -8.0f, 0.0f, 0.0f);
    CSS_AT(CSS_FARM, -0.5f, 0.5f, 0.0f, 0.0f);
    CSS_AT(CSS_FARM, -3560.0f, -3256.0f, -3520.0f, -3200.0f);
    CSS_AT(CSS_ZIG, -1024.0f, -1024.0f, -1056.0f, -1056.0f);
    CSS_AT(CSS_ZIG, -961.0f, -961.0f, -992.0f, -992.0f);
    CSS_AT(CSS_ZIG, 1087.0f, 1024.0f, 1056.0f, 1056.0f);
    CSS_AT(CSS_ZIG, 8.0f, -8.0f, 32.0f, -32.0f);
    CSS_AT(CSS_ZIG, -0.5f, 0.5f, -32.0f, 32.0f);
    CSS_AT(CSS_ZIG, 0.0f, 0.0f, 32.0f, 32.0f);
    CSS_AT(CSS_ZIG, -3152.0f, -2928.0f, -3168.0f, -2912.0f);
    CSS_AT(CSS_MILL, 1048.0f, 1063.0f, 1056.0f, 1056.0f);
    css_restore(f);
}

/* An unbuildable patch beside the snapped footprint sends it round the rings of 64-unit steps, first clear spot first:
 * (0, -64), (64, -64), (64, 0), (64, 64), (0, 64), (-64, 64), (-64, 0), (-64, -64), then the next ring from (-64, -128).
 * The patches are walkable, so unbuildable alone moves it. */
TEST(wc3_create_structure_snap, unbuildable_ground_moves_it_round_the_rings) {
    static struct { uint32_t type; float px, py, ex, ey; } const rows[] = {
        { CSS_FARM, 32.0f, -64.0f, -64.0f, 64.0f },
        { CSS_FARM, -160.0f, -64.0f, 64.0f, -64.0f },
        { CSS_FARM, -64.0f, 32.0f, 0.0f, -64.0f },
        { CSS_FARM, -64.0f, -160.0f, 64.0f, 64.0f },
        { CSS_FARM, -64.0f, -64.0f, -64.0f, -128.0f },
        { CSS_FARM, 32.0f, 32.0f, 0.0f, -64.0f },
        { CSS_MILL, 96.0f, -64.0f, -96.0f, 160.0f },
        { CSS_MILL, -256.0f, -64.0f, 32.0f, 32.0f },
        { CSS_MILL, -64.0f, 96.0f, -32.0f, -96.0f },
        { CSS_MILL, -64.0f, -64.0f, 224.0f, -160.0f },
    };
    cssFix_t f = css_install();
    FOR_LOOP(i, sizeof(rows) / sizeof(rows[0])) {
        css_patch(rows[i].px, rows[i].py, WC3_PATH_UNBUILDABLE);
        CSS_AT(rows[i].type, 0.0f, 0.0f, rows[i].ex, rows[i].ey);
        css_patch(rows[i].px, rows[i].py, 0);
    }
    css_restore(f);
}

/* Unwalkable but buildable ground under the whole footprint keeps it in place, as in 1.29.2. */
TEST(wc3_create_structure_snap, unwalkable_ground_alone_keeps_it) {
    cssFix_t f = css_install();
    css_patch(-64.0f, -64.0f, WC3_PATH_UNWALKABLE);
    CSS_AT(CSS_FARM, 0.0f, 0.0f, 0.0f, 0.0f);
    css_restore(f);
}

/* A structure that requires Blight goes to the first spot on the rings whose footprint is all Blight: with Blight from
 * x 960 to 1216 and y 832 to 1088 (terrain corners 1024 and 1152 by 896 and 1024), a Ziggurat asked for at (8, -8)
 * takes (1056, 928) on the 16th ring, before (1056, 992) after it. A Farm, which requires nothing, keeps (0, 0). In
 * 1.29.2 a Ziggurat asked for at (8, -8) went to the Blight an earlier Ziggurat had left at (1056, 1056). */
TEST(wc3_create_structure_snap, a_blight_structure_goes_to_blight) {
    cssFix_t f = css_install();
    G_SetBlightPoint(&MAKE(vec2_t, 1024.0f, 896.0f), true);
    G_SetBlightPoint(&MAKE(vec2_t, 1024.0f, 1024.0f), true);
    G_SetBlightPoint(&MAKE(vec2_t, 1152.0f, 896.0f), true);
    G_SetBlightPoint(&MAKE(vec2_t, 1152.0f, 1024.0f), true);
    CSS_AT(CSS_ZIG, 8.0f, -8.0f, 1056.0f, 928.0f);
    CSS_AT(CSS_FARM, 8.0f, -8.0f, 0.0f, 0.0f);
    css_restore(f);
}

/* Another structure's footprint and a ground unit's collision circle block; footprints that only touch and a flyer do
 * not. The Footman (collision 31) at x 90 reaches 5 into the Farm's footprint, at x 100 it stays 5 outside. */
TEST(wc3_create_structure_snap, structures_and_ground_units_block_flyers_do_not) {
    cssFix_t f = css_install();
    vec2_t const first = css_create(CSS_FARM, 0.0f, 0.0f, true);
    edict_t *foot, *bird;

    T_FEQ(first.x, 0.0f, CSS_EPS); T_FEQ(first.y, 0.0f, CSS_EPS);
    CSS_AT(CSS_FARM, 64.0f, 0.0f, 128.0f, -64.0f);
    CSS_AT(CSS_FARM, 128.0f, 0.0f, 128.0f, 0.0f);
    reset_entities();
    css_publish();
    foot = alloc_test_unit(MAKEFOURCC('h','f','o','o'), 100.0f, 0.0f);
    foot->svflags |= SVF_MONSTER, foot->collision = 31.0f, foot->s.model = 1;
    gi.LinkEntity(foot);
    CSS_AT(CSS_FARM, 0.0f, 0.0f, 0.0f, 0.0f);
    foot->s.origin2.x = foot->s.origin.x = 90.0f;
    gi.LinkEntity(foot);
    CSS_AT(CSS_FARM, 0.0f, 0.0f, -64.0f, 64.0f);
    G_FreeEdict(foot);
    bird = alloc_test_unit(MAKEFOURCC('h','g','r','y'), 0.0f, 0.0f);
    bird->svflags |= SVF_MONSTER, bird->aiflags |= AI_FLYING, bird->collision = 8.0f, bird->s.model = 1;
    gi.LinkEntity(bird);
    CSS_AT(CSS_FARM, 0.0f, 0.0f, 0.0f, 0.0f);
    css_restore(f);
}
#endif
