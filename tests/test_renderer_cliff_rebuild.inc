/* test_renderer_cliff_rebuild.inc - cliffs the map editor raises on a map that had none (issue #410): part of
 * test_renderer_model.c, which includes it after the cliff bake for the renderer's statics and its cliff stand-ins. */

/* A segment's layer_mask is what R_DrawTerrainSegment and the water pass skip it by. A rebuilt segment took the fresh
 * layers but kept the mask registration gave it, water alone on a map without cliffs (a new map: every segment has
 * its water layer), so the cliffs an edit raised there were baked and never drawn: black holes where the faces
 * belong until the map was opened again. The mask follows the layers in every rebuilt segment, both ways. */
TEST(renderer_terrain, map_editor_cliffs_on_a_cliffless_map_are_drawn) {
    enum { W = SEGMENT_SIZE * 2 + 1, H = SEGMENT_SIZE + 1, CLIFF_X = 20, V = W3E_VERTEX_FILE_SIZE_V11 };
    uint32_t const dirt = MAKEFOURCC('L','d','r','t'), water = 1u << MAPLAYERTYPE_WATER;
    uint32_t const cliff = 1u << MAPLAYERTYPE_CLIFF;
    uint32_t grounds[] = { dirt }, cliffs[] = { MAKEFOURCC('C','L','g','r') }, size;
    war3map_t map = { .version = 11, .tileset = 'L', .grounds = grounds, .num_grounds = 1, .cliffs = cliffs,
                      .num_cliffs = 1, .width = W, .height = H };
    vec3_t pos[] = {{-128,0,120}, {-128,64,120}, {-128,128,120}}, norm[] = {{0,0,1}, {0,0,1}, {0,0,1}};
    vec2_t uv[3] = {0}; short tris[] = {0,1,2};
    mdxGeoset_t geo = { .num_vertices = 3, .num_triangles = 3, .vertices = pos, .normals = norm, .texcoord = uv, .triangles = tris };
    mdxModel_t mdx = { .geosets = &geo, .bounds.box = { .min = {-128,0,0}, .max = {0,128,128} } };
    texture_t texture = { .width = 256, .height = 256 }, *saved = texture_load_result;
    int (*read_file)(cstring_t, void **) = ri.FS_ReadFile;
    war3map_t const *saved_world = tr.world;
    ri.MemAlloc = test_alloc; ri.MemFree = test_free;
    reset_registry(); R_SetMapAssetScope(NULL); cliff_model = &mdx;
    ri.FS_ReadFile = test_texture_read; texture_file = ""; texture_load_result = &texture;

    /* registered flat, as ed_newmap makes it: layer 2 everywhere, no cliff, a water layer in each segment */
    uint8_t *w3e = test_w3e_bytes(&(testW3e_t){ W, H, 'L', { dirt }, 1, cliffs[0] }, &size), *file = w3e + size - W * H * V;
    map.vertices = test_alloc(W * H * sizeof(war3mapVertex_t));
    FOR_LOOP(i, W * H) W3E_DecodeVertex(file + i * V, 11, (war3mapVertex_t *)map.vertices + i);
    tr.world = &map, test_segment_water = true;
    R_ResetGroundTextures();
    g_groundTextures[0] = &texture;
    R_W3SetMapTerrainOffsets(&map);
    R_LoadMapSegments(&map), R_FinishCliffs(), R_BuildGroundLayers(&map);
    FOR_EACH_LIST(mapsegment_t, segment, g_mapSegments) T_EQ(segment->layer_mask, water);

    /* rows 2 and up a layer higher left of x = 20, as ed_terrain cliff makes it: CLgr cliffs in the first segment */
    FOR_LOOP(y, H) FOR_LOOP(x, CLIFF_X + 1) if (y >= 2) file[(x + y * W) * V + 6] = 0x03;
    T_ASSERT(_W3M_UpdateMapFile("war3map.w3e", w3e, size));
    R_W3EmitChangedTerrain();
    FOR_EACH_LIST(mapsegment_t, segment, g_mapSegments) {
        uint32_t types = 0;
        FOR_EACH_LIST(maplayer_t, layer, segment->layers) types |= 1u << layer->type;
        T_EQ(segment->layer_mask, types);
        T_EQ(types, segment->sx ? water : water | cliff); /* before: water alone, so the cliffs were skipped */
    }

    /* the cliff lowered away again: the mask drops it with the layer */
    FOR_LOOP(y, H) FOR_LOOP(x, CLIFF_X + 1) if (y >= 2) file[(x + y * W) * V + 6] = 0x02;
    T_ASSERT(_W3M_UpdateMapFile("war3map.w3e", w3e, size));
    R_W3EmitChangedTerrain();
    FOR_EACH_LIST(mapsegment_t, segment, g_mapSegments) T_EQ(segment->layer_mask, water);

    test_segment_water = false;
    R_FreeMapSegments();
    R_FreeMapLayers(&g_groundLayers);
    R_ResetGroundTextures();
    R_ResetCliffCache();
    R_W3ClearTerrainDeformations();
    R_FreeCameraHeightMap(&w3_camera_height);
    test_free(w3e);
    test_free(map.vertices);
    ri.FS_ReadFile = read_file; texture_load_result = saved; cliff_model = NULL; tr.world = saved_world;
}
