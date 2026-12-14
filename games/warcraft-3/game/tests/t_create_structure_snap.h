#ifndef T_CREATE_STRUCTURE_SNAP_H
#define T_CREATE_STRUCTURE_SNAP_H
#ifdef BZ_TESTS

/* The structure fixture of t_create_structure_snap.c, which t_create_structure_spot_limit.c shares: the probe map, the
 * stock footprints and placement flags of its three structures, and CSS_AT, which creates one and checks its centre. */
#include "t_utils.h"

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
static inline gameAssetIO_t css_tga(uint32_t size) {
    uint8_t *tga = calloc(1, 18 + size * size * 3);
    tga[2] = 2, tga[12] = (uint8_t)size, tga[14] = (uint8_t)size, tga[16] = 24;
    FOR_LOOP(i, size * size) tga[18 + i * 3] = 255, tga[18 + i * 3 + 2] = 255;
    return (gameAssetIO_t){ .bytes = tga, .size = 18 + size * size * 3 };
}

/* Serves the three path textures; every other file comes from the fixture archive. */
static inline bool css_access_asset(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    if (mode == GAME_ASSET_READ && io && path) {
        if (!strcasecmp(path, "PathTextures\\4x4SimpleSolid.tga")) return *io = css_tga(4), true;
        if (!strcasecmp(path, "PathTextures\\6x6SimpleSolid.tga")) return *io = css_tga(6), true;
        if (!strcasecmp(path, "PathTextures\\10x10SimpleSolid.tga")) return *io = css_tga(10), true;
    }
    return css_old_access(path, mode, io);
}

/* Republishes the pathmap and bakes the live structures' footprints over it. */
static inline void css_publish(void) {
    setup_test_pathmap(CSS_CELLS, CSS_CELLS, css_pathmap);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { -CSS_HALF, -CSS_HALF }, .max = { CSS_HALF, CSS_HALF }));
    CM_BakeStaticObstacles();
}

static inline cssFix_t css_install(void) {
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

static inline void css_restore(cssFix_t f) {
    reset_entities();
    gi.AccessAsset = css_old_access;
    free_slk_rows(G_SetSLKRows("UnitUI", f.old_ui));
    free_slk_rows(G_SetSLKRows("UnitBalance", f.old_balance));
    free_slk_rows(G_SetSLKRows("UnitData", f.old_data));
    memset(css_pathmap, 0, sizeof(css_pathmap));
    setup_test_world();
}

/* Sets FLAGS on the probe's 128x128 patch whose south-west corner is (px, py), or clears it with 0. */
static inline void css_patch(float px, float py, uint8_t flags) {
    int const x0 = (int)((px + CSS_HALF) / 32.0f), y0 = (int)((py + CSS_HALF) / 32.0f);
    FOR_LOOP(y, 4) FOR_LOOP(x, 4) css_pathmap[(y0 + y) * CSS_CELLS + x0 + x] = flags;
    css_publish();
}

/* CreateUnit's entry, then where the structure stands; it is removed again unless KEEP. */
static inline vec2_t css_create(uint32_t type, float x, float y, bool keep) {
    edict_t *unit = unit_create(0, type, &MAKE(vec2_t, x, y), 270.0f);
    vec2_t at = unit ? unit->s.origin2 : MAKE(vec2_t, NAN, NAN);
    if (unit && !keep) G_FreeEdict(unit), CM_BakeStaticObstacles();
    return at;
}

#define CSS_AT(type, ax, ay, ex, ey) do { \
    vec2_t const at_ = css_create(type, ax, ay, false); \
    T_FEQ(at_.x, ex, CSS_EPS); T_FEQ(at_.y, ey, CSS_EPS); \
} while (0)

#endif
#endif /* T_CREATE_STRUCTURE_SNAP_H */
