#ifdef BZ_TESTS
/*
 * CreateUnit's site search checks the whole path texture, its blue-only ring included (#1787). A Gold Mine's
 * PathTextures\16x16Goldmine.tga is an 8x8 no-walk centre (red and blue) inside a four-texel blue ring (walkable,
 * unbuildable). 1.29.2 kept a created mine farther inside buildable ground than Open Work Work did: asked for 1100
 * north of a start near the map's edge it stood at +1024, ours at +1088; asked for 1500, +1024 against +1280. The
 * search read a texel as part of the footprint only when its red channel was set (color32_t.b holds the file's red),
 * so it checked the centre alone and let the ring lie on unbuildable ground, the mistake #1646 fixed for build orders.
 */
#include "t_utils.h"

#define CSR_CELLS 128 // pathing cells per side; 4096 units, the map centred on the origin
#define CSR_HALF 2048.0f // world units; half the map's side
#define CSR_EDGE 1024.0f // world units; north of this y every cell is unbuildable
#define CSR_MINE 16 // texels per side of retail's PathTextures\16x16Goldmine.tga, 512 units
#define CSR_RING 4 // texels of its blue-only ring round the 8x8 no-walk centre: 128 units
#define CSR_EPS 0.01f // world units; positions are exact multiples of 32

static uint32_t const csr_mine = MAKEFOURCC('n','X','g','l');

static char const csr_data_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"race\"\nC;Y1;X3;K\"pathTex\"\n"
    "C;Y2;X1;K\"nXgl\"\nC;Y2;X2;K\"other\"\nC;Y2;X3;K\"PathTextures\\16x16Goldmine.tga\"\n"
    "E\n";
static char const csr_balance_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"isbldg\"\nC;Y1;X3;K\"preventPlace\"\nC;Y1;X4;K\"requirePlace\"\n"
    "C;Y2;X1;K\"nXgl\"\nC;Y2;X2;K1\nC;Y2;X3;K\"unbuildable\"\nC;Y2;X4;K\"_\"\n"
    "E\n";
static char const csr_ui_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"unitUIID\"\nC;Y1;X2;K\"file\"\n"
    "C;Y2;X1;K\"nXgl\"\nC;Y2;X2;K\"TestUI\\\\Models\\\\ui_panel.mdx\"\n"
    "E\n";

static uint8_t csr_pathmap[CSR_CELLS * CSR_CELLS];
static __typeof__(gi.AccessAsset) csr_old_access;

/* 16x16Goldmine.tga as retail ships it: blue in every texel, red only in the 8x8 centre (file order blue, green,
 * red); every other file comes from the fixture archive. */
static bool csr_access_asset(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    uint8_t *tga;
    if (mode != GAME_ASSET_READ || !io || !path || strcasecmp(path, "PathTextures\\16x16Goldmine.tga"))
        return csr_old_access(path, mode, io);
    tga = calloc(1, 18 + CSR_MINE * CSR_MINE * 3);
    tga[2] = 2, tga[12] = CSR_MINE, tga[14] = CSR_MINE, tga[16] = 24;
    FOR_LOOP(i, CSR_MINE * CSR_MINE) {
        uint32_t const x = i % CSR_MINE, y = i / CSR_MINE;
        bool const ring = x < CSR_RING || y < CSR_RING || x >= CSR_MINE - CSR_RING || y >= CSR_MINE - CSR_RING;
        tga[18 + i * 3] = 255, tga[18 + i * 3 + 2] = ring ? 0 : 255;
    }
    *io = (gameAssetIO_t){ .bytes = tga, .size = 18 + CSR_MINE * CSR_MINE * 3 };
    return true;
}

/* CreateUnit's entry for the mine, then where it stands; it is removed again. */
static vec2_t csr_create(float x, float y) {
    edict_t *unit = unit_create(0, csr_mine, &MAKE(vec2_t, x, y), 270.0f);
    vec2_t const at = unit ? unit->s.origin2 : MAKE(vec2_t, NAN, NAN);
    if (unit) G_FreeEdict(unit), CM_BakeStaticObstacles();
    return at;
}

/* Buildable ground ends at y 1024. A mine asked for at 832 or 896 has its centre on buildable ground but its ring
 * across the edge; it goes south until the whole 512-unit square is buildable, to 768. One asked for at 768 fits. */
TEST(wc3_create_structure_ring, a_created_mine_keeps_its_ring_on_buildable_ground) {
    slkTestData_t *data = parse_slk_string(csr_data_slk), *balance = parse_slk_string(csr_balance_slk);
    slkTestData_t *ui = parse_slk_string(csr_ui_slk);
    slkTestData_t *old_data, *old_balance, *old_ui;
    vec2_t at;

    reset_entities();
    setup_test_world();
    FOR_LOOP(y, CSR_CELLS) FOR_LOOP(x, CSR_CELLS)
        csr_pathmap[y * CSR_CELLS + x] = (float)y * 32.0f - CSR_HALF >= CSR_EDGE ? WC3_PATH_UNBUILDABLE : 0;
    setup_test_pathmap(CSR_CELLS, CSR_CELLS, csr_pathmap);
    CM_SetupTestWorldBounds(&MAKE(box2_t, .min = { -CSR_HALF, -CSR_HALF }, .max = { CSR_HALF, CSR_HALF }));
    CM_BakeStaticObstacles();
    old_data = G_SetSLKRows("UnitData", data);
    old_balance = G_SetSLKRows("UnitBalance", balance);
    old_ui = G_SetSLKRows("UnitUI", ui);
    csr_old_access = gi.AccessAsset;
    gi.AccessAsset = csr_access_asset;

    at = csr_create(0.0f, 768.0f);
    T_FEQ(at.x, 0.0f, CSR_EPS); T_FEQ(at.y, 768.0f, CSR_EPS);
    at = csr_create(0.0f, 832.0f);
    T_FEQ(at.y, 768.0f, CSR_EPS);
    T_ASSERT(fabsf(at.x) <= 64.0f + CSR_EPS);
    at = csr_create(0.0f, 896.0f);
    T_FEQ(at.y, 768.0f, CSR_EPS);
    T_ASSERT(fabsf(at.x) <= 128.0f + CSR_EPS);

    reset_entities();
    gi.AccessAsset = csr_old_access;
    free_slk_rows(G_SetSLKRows("UnitUI", old_ui));
    free_slk_rows(G_SetSLKRows("UnitBalance", old_balance));
    free_slk_rows(G_SetSLKRows("UnitData", old_data));
    memset(csr_pathmap, 0, sizeof(csr_pathmap));
    setup_test_world();
}
#endif
