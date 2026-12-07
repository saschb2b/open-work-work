#ifdef BZ_TESTS
/*
 * A building's path texture marks walkable, unbuildable cells in blue. The Town Hall's PathTextures\16x16Simple.tga
 * puts a two-texel (64-unit) blue ring round its 12x12 no-walk centre, and 1.29.2 refuses a Farm whose footprint
 * covers that ring (IssueBuildOrderById returns false for a Farm flush against the centre and builds one flush against
 * the ring's outside). The engine stamped only the red and green channels, so a Farm could be placed flush against the
 * hall: on (2)PlunderIsle a computer Human walled its Town Hall's south side with four Farms and its miners lost the
 * way to drop gold. The ring must be unbuildable and stay walkable.
 */
#include "test.h"
#include "../g_local.h"

edict_t *alloc_test_unit(uint32_t class_id, float x, float y);
void setup_test_world(void);
void reset_entities(void);
slkTestData_t *parse_slk_string(char const *slk_text);
void free_slk_rows(slkTestData_t *rows);

#define UBR_HALL 16 // texels per side of retail's PathTextures\16x16Simple.tga (the Town Hall's), 512 units
#define UBR_RING 2 // texels of its blue-only ring round the 12x12 no-walk centre: 64 units
#define UBR_FARM 4 // texels per side of retail's PathTextures\4x4SimpleSolid.tga (the Farm's), red and blue throughout

/* A Farm-sized building whose path texture is the Farm's. */
static char const ubr_data_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"unitID\"\nC;Y1;X2;K\"race\"\nC;Y1;X3;K\"pathTex\"\n"
    "C;Y2;X1;K\"hXfm\"\nC;Y2;X2;K\"human\"\nC;Y2;X3;K\"PathTextures\\4x4SimpleSolid.tga\"\n"
    "E\n";
static char const ubr_balance_slk[] =
    "ID;PWXL;N;E\n"
    "C;Y1;X1;K\"unitBalanceID\"\nC;Y1;X2;K\"isbldg\"\n"
    "C;Y2;X1;K\"hXfm\"\nC;Y2;X2;K1\n"
    "E\n";

/* A 24-bit TGA of SIZE texels whose outer RING texels are blue only (walkable, unbuildable) and the rest red and blue
 * (no-walk, unbuildable, flyable), as retail's 16x16Simple.tga (ring 2) and 4x4SimpleSolid.tga (ring 0) are. */
static gameAssetIO_t ubr_tga(uint32_t size, uint32_t ring) {
    uint8_t *tga = calloc(1, 18 + size * size * 3);
    tga[2] = 2, tga[12] = (uint8_t)size, tga[14] = (uint8_t)size, tga[16] = 24;
    FOR_LOOP(i, size * size) {
        uint32_t const x = i % size, y = i / size;
        bool const edge = x < ring || y < ring || x >= size - ring || y >= size - ring;
        tga[18 + i * 3] = 255, tga[18 + i * 3 + 2] = edge ? 0 : 255;
    }
    return (gameAssetIO_t){ .bytes = tga, .size = 18 + size * size * 3 };
}

/* The game files this test serves: the two retail path textures, built in ubr_tga. */
static bool ubr_access_asset(cstring_t path, gameAssetMode_t mode, gameAssetIO_t *io) {
    if (mode != GAME_ASSET_READ || !io || !path) return false;
    if (!strcasecmp(path, "PathTextures\\16x16Simple.tga")) return *io = ubr_tga(UBR_HALL, UBR_RING), true;
    if (!strcasecmp(path, "PathTextures\\4x4SimpleSolid.tga")) return *io = ubr_tga(UBR_FARM, 0), true;
    return false;
}

/* A Town Hall at the origin, a cell corner of the test world's 32-unit grid, with 16x16Simple.tga read as the game
 * reads it: its centre covers -192..192 and its ring reaches 256 units out. */
static edict_t *ubr_hall(void) {
    __typeof__(gi.AccessAsset) old_access = gi.AccessAsset;
    edict_t *hall;
    setup_test_world();
    reset_entities();
    hall = alloc_test_unit(MAKEFOURCC('h','t','o','w'), 0.0f, 0.0f);
    hall->svflags |= SVF_MONSTER;
    hall->s.flags |= EF_BUILDING;
    gi.AccessAsset = ubr_access_asset;
    hall->pathtex = M_LoadPathTex("PathTextures\\16x16Simple.tga");
    gi.AccessAsset = old_access;
    gi.LinkEntity(hall);
    CM_BakeStaticObstacles();
    return hall;
}

static void ubr_free_hall(edict_t *hall) {
    gi.MemFree(hall->pathtex);
    hall->pathtex = NULL;
    CM_BakeStaticObstacles();
}

/* The ring's cells read unbuildable but stay walkable and flyable; the centre's read no-walk and unbuildable. */
TEST(wc3_unbuildable_ring, blue_path_texels_stamp_unbuildable_and_stay_walkable) {
    edict_t *hall = ubr_hall();
    vec2_t const ring = { 0.0f, -224.0f }, centre = { 0.0f, -176.0f }, outside = { 0.0f, -272.0f };
    uint8_t flags = 0;

    T_NOT_NULL(hall->pathtex);
    T_ASSERT(CM_GetPathingFlagsAt(&ring, &flags));
    T_EQ(flags, WC3_PATH_UNBUILDABLE);
    T_ASSERT(CM_PointIsPathableForRadius(&ring, 0.0f));
    T_ASSERT(CM_GetPathingFlagsAt(&centre, &flags));
    T_EQ(flags, WC3_PATH_UNWALKABLE | WC3_PATH_UNBUILDABLE | WC3_PATH_UNSWIMMABLE);
    T_ASSERT(CM_GetPathingFlagsAt(&outside, &flags));
    T_EQ(flags, 0);
    ubr_free_hall(hall);
    T_ASSERT(CM_GetPathingFlagsAt(&ring, &flags));
    T_EQ(flags, 0);
}

/* As in 1.29.2: a Farm flush against the hall's centre (over the ring) is refused on every side, one flush against
 * the ring's outside is placed. */
TEST(wc3_unbuildable_ring, farm_cannot_cover_town_hall_ring) {
    uint32_t const farm = MAKEFOURCC('h','X','f','m');
    slkTestData_t *data = parse_slk_string(ubr_data_slk), *balance = parse_slk_string(ubr_balance_slk);
    slkTestData_t *old_data = G_SetSLKRows("UnitData", data), *old_balance = G_SetSLKRows("UnitBalance", balance);
    edict_t *hall = ubr_hall();
    edict_t *builder = alloc_test_unit(MAKEFOURCC('h','p','e','a'), -800.0f, -800.0f);
    static vec2_t const flush[] = { { 0, -256 }, { 0, 256 }, { -256, 0 }, { 256, 0 } };
    static vec2_t const clear[] = { { 0, -320 }, { 0, 320 }, { -320, 0 }, { 320, 0 } };
    __typeof__(gi.AccessAsset) old_access = gi.AccessAsset;

    gi.AccessAsset = ubr_access_asset;
    FOR_LOOP(i, sizeof(flush) / sizeof(flush[0])) {
        T_EQ(G_EvaluateBuildPlacement(builder, farm, &flush[i], NULL), PLACE_TERRAIN_BLOCKED);
        T_EQ(G_EvaluateBuildPlacement(builder, farm, &clear[i], NULL), PLACE_OK);
    }
    ubr_free_hall(hall);
    T_EQ(G_EvaluateBuildPlacement(builder, farm, &flush[0], NULL), PLACE_OK);
    gi.AccessAsset = old_access;
    free_slk_rows(G_SetSLKRows("UnitBalance", old_balance));
    free_slk_rows(G_SetSLKRows("UnitData", old_data));
}
#endif
