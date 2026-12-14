#ifdef BZ_TESTS
/*
 * A build order checks the whole path texture, its blue-only ring included (#1646). The Town Hall's
 * PathTextures\16x16Simple.tga has a 12x12 no-walk centre (red and blue) inside a two-texel blue ring (walkable,
 * unbuildable). 1.29.2 refused a Town Hall wherever that ring would cover unbuildable ground: on (2)PlunderIsle, round
 * both mines, it refused one more 64-unit step from every edge of the buildable ground than Open Work Work did
 * (trigger IssueBuildOrderById over a grid). The engine read a texel as part of the footprint only when its red
 * channel was set (color32_t.b holds the file's red), so it checked the centre alone; with every texel checked, the
 * native grids match retail's at all 3340 points of the two probes.
 */
#include "t_utils.h"

#define PPR_HALL 16 // texels per side of retail's PathTextures\16x16Simple.tga, 512 units
#define PPR_RING 2 // texels of its blue-only ring round the 12x12 no-walk centre: 64 units

static char const ppr_data_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"race\"\nC;Y1;X3;K\"pathTex\"\n"
    "C;Y2;X1;K\"hXth\"\nC;Y2;X2;K\"human\"\nC;Y2;X3;K\"PathTextures\\16x16Simple.tga\"\n"
    "E\n";
static char const ppr_balance_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"isbldg\"\n"
    "C;Y2;X1;K\"hXth\"\nC;Y2;X2;K1\n"
    "E\n";

/* 16x16Simple.tga as retail ships it: blue in every texel, red only in the 12x12 centre (file order blue, green,
 * red). */
static bool ppr_access_asset(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    uint8_t *tga;
    if (mode != GAME_ASSET_READ || !io || !path || strcasecmp(path, "PathTextures\\16x16Simple.tga")) return false;
    tga = calloc(1, 18 + PPR_HALL * PPR_HALL * 3);
    tga[2] = 2, tga[12] = PPR_HALL, tga[14] = PPR_HALL, tga[16] = 24;
    FOR_LOOP(i, PPR_HALL * PPR_HALL) {
        uint32_t const x = i % PPR_HALL, y = i / PPR_HALL;
        bool const ring = x < PPR_RING || y < PPR_RING || x >= PPR_HALL - PPR_RING || y >= PPR_HALL - PPR_RING;
        tga[18 + i * 3] = 255, tga[18 + i * 3 + 2] = ring ? 0 : 255;
    }
    *io = (gameAssetIO_t){ .bytes = tga, .size = 18 + PPR_HALL * PPR_HALL * 3 };
    return true;
}

/* A hall at the origin stamps its centre and ring (unbuildable out to 256); a second one 448 east would put only its
 * ring on the first one's ring, 512 east nothing at all. */
TEST(wc3_placement_path_ring, a_hall_whose_ring_covers_unbuildable_ground_is_refused) {
    uint32_t const hall_id = MAKEFOURCC('h','X','t','h');
    slkTestData_t *data = parse_slk_string(ppr_data_slk), *balance = parse_slk_string(ppr_balance_slk);
    slkTestData_t *old_data = G_SetSLKRows("UnitData", data), *old_balance = G_SetSLKRows("UnitBalance", balance);
    __typeof__(gi.AccessAsset) old_access = gi.AccessAsset;
    vec2_t const ring_over = { 448.0f, 0.0f }, clear = { 512.0f, 0.0f };
    edict_t *hall, *builder;

    setup_test_world();
    reset_entities();
    gi.AccessAsset = ppr_access_asset;
    hall = alloc_test_unit(hall_id, 0.0f, 0.0f);
    hall->svflags |= SVF_MONSTER, hall->s.flags |= EF_BUILDING;
    hall->pathtex = M_LoadPathTex("PathTextures\\16x16Simple.tga");
    gi.LinkEntity(hall);
    CM_BakeStaticObstacles();
    builder = alloc_test_unit(MAKEFOURCC('h','p','e','a'), -800.0f, -800.0f);
    T_EQ(G_EvaluateBuildPlacement(builder, hall_id, &ring_over, NULL), PLACE_TERRAIN_BLOCKED);
    T_EQ(G_EvaluateBuildPlacement(builder, hall_id, &clear, NULL), PLACE_OK);
    gi.MemFree(hall->pathtex);
    hall->pathtex = NULL;
    CM_BakeStaticObstacles();
    gi.AccessAsset = old_access;
    free_slk_rows(G_SetSLKRows("UnitBalance", old_balance));
    free_slk_rows(G_SetSLKRows("UnitData", old_data));
}

#endif
