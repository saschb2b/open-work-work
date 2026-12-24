/* test_renderer_dirt.inc - the ground Blight turned to dirt (issue #3092): part of test_renderer_model.c, which includes
 * it after the cliff bake for the renderer's statics and its cliff stand-ins. */

enum {
    BGD_W = SEGMENT_SIZE * 2 + 1,
    BGD_H = SEGMENT_SIZE + 1,
    BGD_PER = 4, /* mask cells of 32 units a tile side, as the server sends */
    BGD_CELLS_W = (BGD_W - 1) * BGD_PER,
    BGD_CELLS_H = (BGD_H - 1) * BGD_PER,
};

/* The mask as the server sends it with corner x, y on dirt or no longer (WC3_IsDirtCorner), Blight or none on it. */
static void bgd_turn(terrainMask_t *mask, uint8_t *cells, uint32_t x, uint32_t y, bool dirt) {
    cells[x * BGD_PER + BGD_PER - 1 + (y * BGD_PER + BGD_PER - 1) * BGD_CELLS_W] = dirt;
    mask->generation++;
}

/* The client showed the old grass again as soon as Blight was cleared, where 1.29.2 leaves the map's dirt. Such a corner
 * is drawn with that ground, whether Blight still lies on it or not, only its segment is baked again, and a cliff's own
 * tile stays over it. A replay that goes back before the Blight shows the map's tile again. */
TEST(renderer_terrain, a_corner_blight_turned_to_dirt_is_drawn_with_it) {
    enum { CLIFF_X = 20, V = W3E_VERTEX_FILE_SIZE_V11 };
    static uint8_t cells[BGD_CELLS_W * BGD_CELLS_H];
    uint32_t const grass = MAKEFOURCC('L','g','r','s'), dirt = MAKEFOURCC('L','d','r','t');
    uint32_t grounds[] = { grass, dirt, MAKEFOURCC('L','d','r','o') }, cliffs[] = { MAKEFOURCC('C','L','g','r') }, size;
    war3map_t map = { .version = 11, .tileset = 'L', .grounds = grounds, .num_grounds = 3, .cliffs = cliffs,
                      .num_cliffs = 1, .width = BGD_W, .height = BGD_H };
    terrainMask_t mask = { .cells = cells, .width = BGD_CELLS_W, .height = BGD_CELLS_H, .cell_size = 32 };
    vec3_t pos[] = {{-128,0,120}, {-128,64,120}, {-128,128,120}}, norm[] = {{0,0,1}, {0,0,1}, {0,0,1}};
    vec2_t uv[3] = {0}; short tris[] = {0,1,2};
    mdxGeoset_t geo = { .num_vertices = 3, .num_triangles = 3, .vertices = pos, .normals = norm, .texcoord = uv, .triangles = tris };
    mdxModel_t mdx = { .geosets = &geo, .bounds.box = { .min = {-128,0,0}, .max = {0,128,128} } };
    texture_t texture = { .width = 256, .height = 256 }, *saved = texture_load_result;
    war3map_t const *saved_world = tr.world;
    ri.MemAlloc = test_alloc; ri.MemFree = test_free;
    reset_registry(); R_SetMapAssetScope(NULL); cliff_model = &mdx;
    texture_load_result = &texture;
    memset(cells, 0, sizeof(cells));

    /* grass everywhere, rows 2 and up a layer higher left of x = 20, so CLgr cliffs run there and paint Lgrs */
    uint8_t *w3e = test_w3e_bytes(&(testW3e_t){ BGD_W, BGD_H, 'L', { grass, dirt }, 2, cliffs[0] }, &size);
    uint8_t *file = w3e + size - BGD_W * BGD_H * V;
    FOR_LOOP(y, BGD_H) FOR_LOOP(x, CLIFF_X + 1) if (y >= 2) file[(x + y * BGD_W) * V + 6] = 0x03;
    map.vertices = test_alloc(BGD_W * BGD_H * sizeof(war3mapVertex_t));
    FOR_LOOP(i, BGD_W * BGD_H) W3E_DecodeVertex(file + i * V, 11, (war3mapVertex_t *)map.vertices + i);
    tr.world = &map;
    R_ResetGroundTextures();
    FOR_LOOP(l, 3) g_groundTextures[l] = &texture;
    R_W3SetMapTerrainOffsets(&map);
    R_LoadMapSegments(&map), R_FinishCliffs(), R_BuildGroundLayers(&map);

    /* no Blight has been: nothing to do */
    mask.generation = 1;
    T_ASSERT(!R_W3TurnDirt(&map, &mask, R_W3MarkMapVertex));

    /* (45, 20) in the second segment turned: Ldro has the lowest blightPri; the first segment stays as drawn */
    bgd_turn(&mask, cells, 45, 20, true);
    T_ASSERT(R_W3TurnDirt(&map, &mask, R_W3MarkMapVertex));
    T_EQ(w3_terrain_dirty_segments[0], 0);
    T_EQ(w3_terrain_dirty_segments[1], 1);
    R_W3EmitChangedTerrain();
    T_EQ(GetWar3MapVertex(&map, 45, 20)->ground, 2);
    T_EQ(GetWar3MapVertex(&map, 46, 20)->ground, 0);
    T_EQ(g_groundBatches[2].layer->num_vertices, 4 * 6);
    FOR_LOOP(l, 3) T_ASSERT(test_ground_batch_is_fresh(&map, l));
    T_ASSERT(!R_W3TurnDirt(&map, &mask, R_W3MarkMapVertex)); /* the same mask again */

    /* a cliff's corner keeps the cliff's Lgrs, the corner beside it turns */
    bgd_turn(&mask, cells, 5, 1, true);
    bgd_turn(&mask, cells, 5, 0, true);
    T_ASSERT(R_W3TurnDirt(&map, &mask, R_W3MarkMapVertex));
    T_EQ(w3_terrain_dirty_segments[0], 1);
    R_W3EmitChangedTerrain();
    T_EQ(GetWar3MapVertex(&map, 5, 1)->ground, 0);
    T_EQ(GetWar3MapVertex(&map, 5, 0)->ground, 2);
    FOR_LOOP(l, 3) T_ASSERT(test_ground_batch_is_fresh(&map, l));

    /* a replay goes back: the map's own grass, and the dirt's layer has no tile left */
    bgd_turn(&mask, cells, 45, 20, false);
    bgd_turn(&mask, cells, 5, 1, false);
    bgd_turn(&mask, cells, 5, 0, false);
    T_ASSERT(R_W3TurnDirt(&map, &mask, R_W3MarkMapVertex));
    R_W3EmitChangedTerrain();
    T_EQ(GetWar3MapVertex(&map, 45, 20)->ground, 0);
    T_EQ(GetWar3MapVertex(&map, 5, 0)->ground, 0);
    T_EQ(g_groundBatches[2].layer->num_vertices, 0);
    FOR_LOOP(l, 3) T_ASSERT(test_ground_batch_is_fresh(&map, l));

    /* the next map starts without dirt */
    bgd_turn(&mask, cells, 45, 20, true);
    T_ASSERT(R_W3TurnDirt(&map, &mask, R_W3MarkMapVertex));
    R_W3SetMapTerrainOffsets(&map);
    T_EQ(R_W3DirtGround(45 + 20 * BGD_W, 0), 0);
    T_ASSERT(R_W3TurnDirt(&map, &mask, R_W3MarkMapVertex)); /* the same generation, read anew */
    T_EQ(R_W3DirtGround(45 + 20 * BGD_W, 0), 2);

    R_FreeMapSegments();
    R_FreeMapLayers(&g_groundLayers);
    R_ResetGroundTextures();
    R_ResetCliffCache();
    R_W3ClearTerrainDeformations();
    test_free(w3e);
    test_free(map.vertices);
    texture_load_result = saved; cliff_model = NULL; tr.world = saved_world;
}

/* A map without a ground tile the table knows has no dirt, and the map editor's mask of one cell a tile turns none. */
TEST(renderer_terrain, no_dirt_without_a_tile_or_the_games_mask) {
    static war3mapVertex_t verts[(SEGMENT_SIZE + 1) * (SEGMENT_SIZE + 1)];
    static uint8_t cells[SEGMENT_SIZE * BGD_PER * SEGMENT_SIZE * BGD_PER];
    uint32_t unknown[] = { MAKEFOURCC('N','o','n','e') }, known[] = { MAKEFOURCC('L','g','r','s') };
    war3map_t map = { .width = SEGMENT_SIZE + 1, .height = SEGMENT_SIZE + 1, .vertices = verts, .grounds = unknown,
                      .num_grounds = 1 };
    terrainMask_t mask = { .cells = cells, .width = SEGMENT_SIZE * BGD_PER, .height = SEGMENT_SIZE * BGD_PER,
                           .cell_size = 32, .generation = 5 };
    ri.MemAlloc = test_alloc; ri.MemFree = test_free;
    memset(cells, 1, sizeof(cells));
    R_W3SetMapTerrainOffsets(&map);
    T_ASSERT(!R_W3TurnDirt(&map, &mask, R_W3MarkMapVertex));
    map.grounds = known;
    mask = (terrainMask_t){ .cells = cells, .width = SEGMENT_SIZE, .height = SEGMENT_SIZE, .cell_size = 128, .generation = 6 };
    T_ASSERT(!R_W3TurnDirt(&map, &mask, R_W3MarkMapVertex));
    mask = (terrainMask_t){ .generation = 7 }; /* before the first of a game's masks */
    T_ASSERT(!R_W3TurnDirt(&map, &mask, R_W3MarkMapVertex));
    R_W3ClearTerrainDeformations();
}
