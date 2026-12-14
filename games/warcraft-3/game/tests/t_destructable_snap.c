#ifdef BZ_TESTS
#include "t_utils.h"

/* #1639: 1.29.2 moves a destructable with a pathing texture onto the pathing grid, whether CreateDestructable makes
 * it or the map placed it (tools/parity/probes/destructable-snap.j on Lost Temple, and the same probe on a copy whose
 * war3map.doo held off-grid placements). Each expected point below is a retail row. */

static cstring_t const dsn_slk =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"ID\"\nC;Y1;X2;K\"file\"\nC;Y1;X3;K\"targType\"\nC;Y1;X4;K\"HP\"\nC;Y1;X5;K\"pathTex\"\n"
    "C;Y2;X1;K\"YTlb\"\nC;Y2;X2;K\"Doodads\\Test\\Test\"\nC;Y2;X3;K\"debris\"\nC;Y2;X4;K100\n"
    "C;Y2;X5;K\"PathTextures\\2x2Default.tga\"\n"
    "C;Y3;X1;K\"Ytlc\"\nC;Y3;X2;K\"Doodads\\Test\\Test\"\nC;Y3;X3;K\"debris\"\nC;Y3;X4;K100\n"
    "C;Y3;X5;K\"PathTextures\\4x4Default.tga\"\n"
    "C;Y4;X1;K\"XTmx\"\nC;Y4;X2;K\"Doodads\\Test\\Test\"\nC;Y4;X3;K\"debris\"\nC;Y4;X4;K100\n"
    "C;Y4;X5;K\"PathTextures\\8x2Default.tga\"\n"
    "C;Y5;X1;K\"OTsp\"\nC;Y5;X2;K\"Doodads\\Test\\Test\"\nC;Y5;X3;K\"debris\"\nC;Y5;X4;K100\nC;Y5;X5;K\"_\"\n"
    "E\n";

static __typeof__(gi.AccessAsset) dsn_old_access;

/* A 24-bit TGA of w x h blocking texels. */
static gameAssetIO_t dsn_tga(uint8_t w, uint8_t h) {
    uint8_t *tga = calloc(1, 18 + (size_t)w * h * 3);
    tga[2] = 2, tga[12] = w, tga[14] = h, tga[16] = 24;
    FOR_LOOP(i, (uint32_t)w * h) tga[18 + i * 3] = 255;
    return (gameAssetIO_t){ .bytes = tga, .size = 18 + (uint32_t)w * h * 3 };
}

/* Serves the three pathing textures; every other file comes from the fixture archive. */
static bool dsn_access_asset(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    if (mode == GAME_ASSET_READ && io && path) {
        if (!strcasecmp(path, "PathTextures\\2x2Default.tga")) return *io = dsn_tga(2, 2), true;
        if (!strcasecmp(path, "PathTextures\\4x4Default.tga")) return *io = dsn_tga(4, 4), true;
        if (!strcasecmp(path, "PathTextures\\8x2Default.tga")) return *io = dsn_tga(8, 2), true;
    }
    return dsn_old_access(path, mode, io);
}

static slkTestData_t *dsn_install(slkTestData_t **rows) {
    reset_entities();
    setup_test_world();
    *rows = parse_slk_string(dsn_slk);
    dsn_old_access = gi.AccessAsset;
    gi.AccessAsset = dsn_access_asset;
    return G_SetSLKRows("DestructableData", *rows);
}

static void dsn_restore(slkTestData_t *rows, slkTestData_t *saved) {
    reset_entities();
    gi.AccessAsset = dsn_old_access;
    G_SetSLKRows("DestructableData", saved);
    free_slk_rows(rows);
    setup_test_world();
}

/* Per axis the point goes toward 0 to a multiple of 64, then 32 away from 0 where the turned texture is 2 cells past
 * a multiple of 4 across: a 2x2 at 32 + 64k, a 4x4 at 64k, an 8x2 by how its facing turns it. No texture, no move. */
TEST(wc3_destructable_snap, create_destructable_moves_onto_the_pathing_grid) {
    slkTestData_t *rows, *saved = dsn_install(&rows);
    T_ASSERT(run_test_jass(
        "function dsn_at takes integer id, real x, real y, real face, real ex, real ey returns boolean\n"
        "  local destructable d = CreateDestructable(id, x, y, face, 1.0, 0)\n"
        "  return GetDestructableX(d) == ex and GetDestructableY(d) == ey\n"
        "endfunction\n"
        "function main takes nothing returns nothing\n"
        "  call BJassAssert(dsn_at('YTlb', 1852.0, -6204.0, 270.0, 1824.0, -6176.0), \"2x2\")\n"
        "  call BJassAssert(dsn_at('YTlb', -1852.0, 6204.0, 270.0, -1824.0, 6176.0), \"2x2 below 0\")\n"
        "  call BJassAssert(dsn_at('YTlb', 1792.0, -6144.0, 270.0, 1824.0, -6176.0), \"2x2 on the 64 grid\")\n"
        "  call BJassAssert(dsn_at('Ytlc', 1852.0, -6204.0, 270.0, 1792.0, -6144.0), \"4x4\")\n"
        "  call BJassAssert(dsn_at('Ytlc', -1852.0, 6204.0, 270.0, -1792.0, 6144.0), \"4x4 below 0\")\n"
        "  call BJassAssert(dsn_at('XTmx', 1800.0, -6150.0, 0.0, 1824.0, -6144.0), \"8x2 facing 0\")\n"
        "  call BJassAssert(dsn_at('XTmx', 1800.0, -6150.0, 90.0, 1792.0, -6176.0), \"8x2 facing 90\")\n"
        "  call BJassAssert(dsn_at('OTsp', 1852.0, -6204.0, 270.0, 1852.0, -6204.0), \"no pathing texture\")\n"
        "endfunction\n"));
    dsn_restore(rows, saved);
}

/* A war3map.doo placement goes through SP_CallSpawn with its origin and angle set, as G_SpawnEntities does it. */
TEST(wc3_destructable_snap, map_placement_moves_onto_the_pathing_grid) {
    static struct { uint32_t id; vec3_t at; vec2_t want; } const doo[] = {
        { MAKEFOURCC('Y','T','l','b'), { 2380, -6150, 0 }, { 2400, -6176 } },
        { MAKEFOURCC('Y','T','l','b'), { -2380, 6150, 0 }, { -2400, 6176 } },
        { MAKEFOURCC('Y','t','l','c'), { 2650, -6190, 0 }, { 2624, -6144 } },
    };
    slkTestData_t *rows, *saved = dsn_install(&rows);
    FOR_LOOP(i, sizeof(doo) / sizeof(doo[0])) {
        edict_t *ent = G_Spawn();
        ent->class_id = doo[i].id;
        ent->s.origin = doo[i].at;
        ent->facing = DEG2RAD(270);
        ent->s.scale = 1;
        SP_CallSpawn(ent);
        T_FEQ(ent->s.origin.x, doo[i].want.x, 0.001f);
        T_FEQ(ent->s.origin.y, doo[i].want.y, 0.001f);
    }
    dsn_restore(rows, saved);
}

/* CreateAllDestructables rebinds a map placement near the point it names (G_ActivateScriptedDestructable), which
 * must not put it back off the grid. */
TEST(wc3_destructable_snap, rebound_map_placement_stays_on_the_grid) {
    slkTestData_t *rows, *saved = dsn_install(&rows);
    edict_t *ent = G_Spawn(), *got;
    ent->class_id = MAKEFOURCC('Y','T','l','b');
    ent->s.origin = (vec3_t){ 2400, -6176, 0 };
    ent->facing = DEG2RAD(270);
    ent->s.scale = 1;
    SP_CallSpawn(ent);
    G_GetDestructable(ent)->map_placed = true;
    G_SetDestructableScriptBinding(true);
    got = G_CreateDestructable(ent->class_id, 2396, -6170, 0, DEG2RAD(270), 1, 0);
    G_SetDestructableScriptBinding(false);
    T_ASSERT(got == ent);
    T_FEQ(got->s.origin.x, 2400, 0.001f);
    T_FEQ(got->s.origin.y, -6176, 0.001f);
    dsn_restore(rows, saved);
}
#endif
